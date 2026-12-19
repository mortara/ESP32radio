#include "webui.hpp"
#include "radio.hpp"
#include "commands.hpp"
#include "taskqueue.hpp"
#include "pmCommonLib.hpp"
#include <Preferences.h>
#include <radio_logic.h>

// web/index.html, see board_build.embed_txtfiles in platformio.ini
extern const char webui_page_start[] asm("_binary_web_index_html_start");
extern const char webui_page_end[] asm("_binary_web_index_html_end");
extern const char webui_stations_start[] asm("_binary_web_stations_html_start");
extern const char webui_stations_end[] asm("_binary_web_stations_html_end");

namespace
{
    const unsigned long WantedForMs = 5000UL;

    SemaphoreHandle_t s_lock = nullptr;
    String s_state = "{}";
    String s_stations = "{}";
    std::atomic<uint32_t> s_lastRequest{0};
    std::atomic<bool> s_requested{false};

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

    void handleStations(AsyncWebServerRequest *request)
    {
        String copy;
        if(s_lock != nullptr && xSemaphoreTake(s_lock, pdMS_TO_TICKS(200)) == pdTRUE)
        {
            copy = s_stations;
            xSemaphoreGive(s_lock);
        }
        else
        {
            copy = "{}";
        }

        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", copy);
        response->addHeader("Cache-Control", "no-store");
        request->send(response);
    }

    void handleStationsSave(AsyncWebServerRequest *request)
    {
        if(!sameOrigin(request))
        {
            request->send(403, "text/plain", "Forbidden");
            return;
        }

        String list, data;
        if(!formField(request, "list", 8, list) || !formField(request, "data", 4096, data) || list.length() == 0)
        {
            request->send(400, "text/plain", "Bad request");
            return;
        }

        if(!UiQueue.Post([list, data]() { _radio.SaveStations(list, data); }))
        {
            request->send(503, "text/plain", "Busy");
            return;
        }

        request->send(204);
    }

    void handleStationsPlay(AsyncWebServerRequest *request)
    {
        if(!sameOrigin(request))
        {
            request->send(403, "text/plain", "Forbidden");
            return;
        }

        String list, name, value;
        if(!formField(request, "list", 8, list) || !formField(request, "value", 250, value) || list.length() == 0)
        {
            request->send(400, "text/plain", "Bad request");
            return;
        }

        // Only internet stations have a name
        if(request->hasParam("name", true) && !formField(request, "name", 160, name))
        {
            request->send(400, "text/plain", "Bad request");
            return;
        }

        if(!UiQueue.Post([list, name, value]() { _radio.PlayStation(list, name, value); }))
        {
            request->send(503, "text/plain", "Busy");
            return;
        }

        request->send(204);
    }

    // list=<band> starts a band scan, stop=1 ends the running one
    void handleStationsScan(AsyncWebServerRequest *request)
    {
        if(!sameOrigin(request))
        {
            request->send(403, "text/plain", "Forbidden");
            return;
        }

        String list;
        bool stop = request->hasParam("stop", true);
        if(!stop && (!formField(request, "list", 8, list) || list.length() == 0))
        {
            request->send(400, "text/plain", "Bad request");
            return;
        }

        if(!UiQueue.Post([list]() { _radio.ScanBand(list); }))
        {
            request->send(503, "text/plain", "Busy");
            return;
        }

        request->send(204);
    }

    void handleState(AsyncWebServerRequest *request)
    {
        s_lastRequest = millis();
        s_requested = true;

        String copy;
        if(s_lock != nullptr && xSemaphoreTake(s_lock, pdMS_TO_TICKS(200)) == pdTRUE)
        {
            copy = s_state;
            xSemaphoreGive(s_lock);
        }
        else
        {
            copy = "{}";
        }

        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", copy);
        response->addHeader("Cache-Control", "no-store");
        request->send(response);
    }

    void handleCommand(AsyncWebServerRequest *request)
    {
        if(!sameOrigin(request))
        {
            request->send(403, "text/plain", "Forbidden");
            return;
        }

        if(request->hasParam("c", true))
        {
            String value = request->getParam("c", true)->value();
            Command cmd = value.length() == 1 ? CommandFromChar(value[0]) : Command::None;

            if(cmd == Command::None)
            {
                request->send(400, "text/plain", "Unknown command");
                return;
            }

            if(!UiQueue.Post([cmd]() { _radio.ExecuteCommand(cmd); }))
            {
                request->send(503, "text/plain", "Busy");
                return;
            }
        }
        else if(request->hasParam("a", true))
        {
            String action = request->getParam("a", true)->value();
            String value = request->hasParam("v", true) ? request->getParam("v", true)->value() : String("");

            if(action.length() > 16 || value.length() > 128)
            {
                request->send(400, "text/plain", "Too long");
                return;
            }

            if(!UiQueue.Post([action, value]() { _radio.HandleWebAction(action, value); }))
            {
                request->send(503, "text/plain", "Busy");
                return;
            }
        }
        else
        {
            request->send(400, "text/plain", "Nothing to do");
            return;
        }

        request->send(204);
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
        pmCommonLib.WebServer.RegisterOn("/api/cmd", handleCommand, HTTP_POST);

        // None of these paths is a sub path of another one: the server would
        // hand "/api/stations/..." to the handler of "/api/stations".
        pmCommonLib.WebServer.RegisterOn("/stations", handleStationsPage);
        pmCommonLib.WebServer.RegisterOn("/api/stations", handleStations);
        pmCommonLib.WebServer.RegisterOn("/api/stations-save", handleStationsSave, HTTP_POST);
        pmCommonLib.WebServer.RegisterOn("/api/stations-play", handleStationsPlay, HTTP_POST);
        pmCommonLib.WebServer.RegisterOn("/api/stations-scan", handleStationsScan, HTTP_POST);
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

    void PublishStations(String &&json)
    {
        if(s_lock == nullptr)
            return;

        // Rare and must not get lost, so this waits for the lock
        if(xSemaphoreTake(s_lock, portMAX_DELAY) == pdTRUE)
        {
            s_stations = std::move(json);
            xSemaphoreGive(s_lock);
        }
    }

    void Publish(String &&json)
    {
        if(s_lock == nullptr)
            return;

        if(xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) == pdTRUE)
        {
            s_state = std::move(json);
            xSemaphoreGive(s_lock);
        }
    }
}