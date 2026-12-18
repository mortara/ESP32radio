#include "webui.hpp"
#include "radio.hpp"
#include "commands.hpp"
#include "taskqueue.hpp"
#include "pmCommonLib.hpp"

// web/index.html, see board_build.embed_txtfiles in platformio.ini
extern const char webui_page_start[] asm("_binary_web_index_html_start");
extern const char webui_page_end[] asm("_binary_web_index_html_end");

namespace
{
    const unsigned long WantedForMs = 5000UL;

    SemaphoreHandle_t s_lock = nullptr;
    String s_state = "{}";
    std::atomic<uint32_t> s_lastRequest{0};
    std::atomic<bool> s_requested{false};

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

    void handlePage(AsyncWebServerRequest *request)
    {
        // Setup access point without WiFi: the visitor wants the WiFi settings
        if(!WiFi.isConnected())
        {
            request->redirect("/config/wifi.html");
            return;
        }

        // The embedded text ends with a 0 byte that is not part of the page
        size_t length = (size_t)(webui_page_end - webui_page_start);
        if(length > 0 && webui_page_start[length - 1] == 0)
            length--;

        AsyncWebServerResponse *response = request->beginResponse(200, "text/html; charset=utf-8", (const uint8_t *)webui_page_start, length);
        response->addHeader("Cache-Control", "no-cache");
        request->send(response);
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

        pmCommonLib.WebServer.RegisterOn("/", handlePage);
        pmCommonLib.WebServer.RegisterOn("/api/state", handleState);
        pmCommonLib.WebServer.RegisterOn("/api/cmd", handleCommand, HTTP_POST);
    }

    bool Wanted()
    {
        return s_requested && (millis() - s_lastRequest.load()) < WantedForMs;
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