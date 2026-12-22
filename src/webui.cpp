#include "webui.hpp"
#include "radio.hpp"
#include "commands.hpp"
#include "lock.hpp"
#include "taskqueue.hpp"
#include "pmCommonLib.hpp"
#include <Preferences.h>
#include <atomic>
#include <functional>
#include <radio_logic.h>

// The pages from web/, see board_build.embed_txtfiles in platformio.ini
extern const char webui_page_start[] asm("_binary__pio_web_index_html_start");
extern const char webui_page_end[] asm("_binary__pio_web_index_html_end");
extern const char webui_stations_start[] asm("_binary__pio_web_stations_html_start");
extern const char webui_stations_end[] asm("_binary__pio_web_stations_html_end");

namespace
{
    const unsigned long WantedForMs = 5000UL;

    SemaphoreHandle_t s_lock = nullptr;
    String s_state = "{}";
    String s_stations = "{}";
    std::atomic<uint32_t> s_lastRequest{0};
    std::atomic<bool> s_requested{false};

    // "inet" or the name of a tuner band
    const size_t MaxListLength = 8;

    const char *const PrefsName = "webui";
    std::atomic<uint8_t> s_theme{0};

    // Same idea as in pmCommonLib: a form or script on another website must
    // not be able to operate the radio through the visitor's browser.
    bool sameOrigin(AsyncWebServerRequest *request)
    {
        if(!request->hasHeader("Origin"))
            return true;

        String origin = request->header("Origin");
        int scheme = origin.indexOf("://");
        if(scheme >= 0)
            origin = origin.substring(scheme + 3);

        return origin.equalsIgnoreCase(request->host());
    }

    void sendEmbedded(AsyncWebServerRequest *request, const char *start, const char *end)
    {
        // Setup access point without WiFi: the visitor wants the WiFi settings
        if(!WiFi.isConnected())
        {
            request->redirect("/config/wifi.html");
            return;
        }

        // The embedded text ends with a 0 byte that is not part of the page
        size_t length = (size_t)(end - start);
        if(length > 0 && start[length - 1] == 0)
            length--;

        AsyncWebServerResponse *response = request->beginResponse(200, "text/html; charset=utf-8", (const uint8_t *)start, length);
        response->addHeader("Cache-Control", "no-cache");
        // The page reads the design from this before it draws anything
        response->addHeader("Set-Cookie", String("theme=") + WebUi::Theme() + "; Path=/; Max-Age=31536000; SameSite=Lax");
        request->send(response);
    }

    void handlePage(AsyncWebServerRequest *request)
    {
        sendEmbedded(request, webui_page_start, webui_page_end);
    }

    void handleStationsPage(AsyncWebServerRequest *request)
    {
        sendEmbedded(request, webui_stations_start, webui_stations_end);
    }

    // A form field of a POST request. False if it is missing or too long.
    bool formField(AsyncWebServerRequest *request, const char *name, size_t maxLength, String &out)
    {
        if(!request->hasParam(name, true))
            return false;

        out = request->getParam(name, true)->value();
        return out.length() <= maxLength;
    }

    // As formField(), but the text must not be empty
    bool requiredField(AsyncWebServerRequest *request, const char *name, size_t maxLength, String &out)
    {
        return formField(request, name, maxLength, out) && out.length() > 0;
    }

    // An optional field: false only if it is there and too long
    bool optionalField(AsyncWebServerRequest *request, const char *name, size_t maxLength, String &out)
    {
        return !request->hasParam(name, true) || formField(request, name, maxLength, out);
    }

    void badRequest(AsyncWebServerRequest *request, const char *reason = "Bad request")
    {
        request->send(400, "text/plain", reason);
    }

    // Lets the main loop do the work. The answer only says that it will.
    void handToRadio(AsyncWebServerRequest *request, std::function<void()> work)
    {
        if(UiQueue.Post(std::move(work)))
            request->send(204);
        else
            request->send(503, "text/plain", "Busy");
    }

    // Everything that operates the radio is only accepted from its own pages
    ArRequestHandlerFunction guarded(ArRequestHandlerFunction handler)
    {
        return [handler](AsyncWebServerRequest *request) {
            if(sameOrigin(request))
                handler(request);
            else
                request->send(403, "text/plain", "Forbidden");
        };
    }

    // Answers with one of the snapshots published by the main loop
    void sendSnapshot(AsyncWebServerRequest *request, const String &snapshot)
    {
        String copy = "{}";
        {
            Lock lock(s_lock, 200);
            if(lock)
                copy = snapshot;
        }

        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", copy);
        response->addHeader("Cache-Control", "no-store");
        request->send(response);
    }

    void handleState(AsyncWebServerRequest *request)
    {
        s_lastRequest = millis();
        s_requested = true;
        sendSnapshot(request, s_state);
    }

    void handleStations(AsyncWebServerRequest *request)
    {
        sendSnapshot(request, s_stations);
    }

    void handleStationsSave(AsyncWebServerRequest *request)
    {
        String list, data;
        if(!requiredField(request, "list", MaxListLength, list) || !formField(request, "data", 4096, data))
            return badRequest(request);

        handToRadio(request, [list, data]() { _radio.SaveStations(list, data); });
    }

    void handleStationsPlay(AsyncWebServerRequest *request)
    {
        // Only internet stations have a name
        String list, name, value;
        if(!requiredField(request, "list", MaxListLength, list) || !formField(request, "value", 250, value) || !optionalField(request, "name", 160, name))
            return badRequest(request);

        handToRadio(request, [list, name, value]() { _radio.PlayStation(list, name, value); });
    }

    // list=<band> starts a band scan, stop=1 ends the running one
    void handleStationsScan(AsyncWebServerRequest *request)
    {
        String list;
        if(!request->hasParam("stop", true) && !requiredField(request, "list", MaxListLength, list))
            return badRequest(request);

        handToRadio(request, [list]() { _radio.ScanBand(list); });
    }

    // c=<command character>
    void handleCommandCharacter(AsyncWebServerRequest *request)
    {
        String value = request->getParam("c", true)->value();
        Command cmd = value.length() == 1 ? CommandFromChar(value[0]) : Command::None;

        if(cmd == Command::None)
            return badRequest(request, "Unknown command");

        handToRadio(request, [cmd]() { _radio.ExecuteCommand(cmd); });
    }

    // a=<action>&v=<value>
    void handleAction(AsyncWebServerRequest *request)
    {
        String action, value;
        if(!formField(request, "a", 16, action) || !optionalField(request, "v", 128, value))
            return badRequest(request, "Too long");

        handToRadio(request, [action, value]() { _radio.HandleWebAction(action, value); });
    }

    void handleCommand(AsyncWebServerRequest *request)
    {
        if(request->hasParam("c", true))
            handleCommandCharacter(request);
        else if(request->hasParam("a", true))
            handleAction(request);
        else
            badRequest(request, "Nothing to do");
    }
}

namespace WebUi
{
    void Begin()
    {
        if(s_lock == nullptr)
            s_lock = xSemaphoreCreateMutex();

        Preferences prefs;
        if(prefs.begin(PrefsName, true))
        {
            uint8_t stored = prefs.getUChar("THEME", 0);
            s_theme = RadioLogic::ThemeName(stored) != nullptr ? stored : 0;
            prefs.end();
        }

        pmCommonLib.WebServer.RegisterOn("/", handlePage);
        pmCommonLib.WebServer.RegisterOn("/api/state", handleState);
        pmCommonLib.WebServer.RegisterOn("/api/cmd", guarded(handleCommand), HTTP_POST);

        // None of these paths is a sub path of another one: the server would
        // hand "/api/stations/..." to the handler of "/api/stations".
        pmCommonLib.WebServer.RegisterOn("/stations", handleStationsPage);
        pmCommonLib.WebServer.RegisterOn("/api/stations", handleStations);
        pmCommonLib.WebServer.RegisterOn("/api/stations-save", guarded(handleStationsSave), HTTP_POST);
        pmCommonLib.WebServer.RegisterOn("/api/stations-play", guarded(handleStationsPlay), HTTP_POST);
        pmCommonLib.WebServer.RegisterOn("/api/stations-scan", guarded(handleStationsScan), HTTP_POST);
    }

    bool Wanted()
    {
        return s_requested && (millis() - s_lastRequest.load()) < WantedForMs;
    }

    const char *Theme()
    {
        return RadioLogic::ThemeName(s_theme.load());
    }

    bool SetTheme(const String &name)
    {
        int index = RadioLogic::ThemeIndex(name.c_str());
        if(index < 0)
            return false;

        if(index == s_theme.load())
            return true;

        s_theme = (uint8_t)index;

        Preferences prefs;
        if(!prefs.begin(PrefsName, false))
        {
            pmLogging.LogLn("Could not open preferences " + String(PrefsName));
            return true;
        }

        prefs.putUChar("THEME", (uint8_t)index);
        prefs.end();
        return true;
    }

    void Publish(String &&json)
    {
        // The next one comes soon: rather skip one than hold up the main loop
        Lock lock(s_lock, 50);
        if(lock)
            s_state = std::move(json);
    }

    void PublishStations(String &&json)
    {
        // Rare and must not get lost, so this waits for the lock
        Lock lock(s_lock);
        if(lock)
            s_stations = std::move(json);
    }
}
