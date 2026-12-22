#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <ArduinoOTA.h>
#include <esp_task_wdt.h>
#include <algorithm>
#include <climits>
#include "radio.hpp"
#include "pmCommonLib.hpp"
#include "debughardware.hpp"

// Optional, not in git: see include/secrets.example.h
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// The main loop drives all displays, buttons and the tuner
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace
{
    // Starting up takes a few seconds. If it hangs (a device on the I2C bus that
    // does not answer, for example), the radio would sit there with "HELLO!" on
    // its display until somebody pulls the plug.
    const uint32_t SetupWatchdogMs = 60000;

    // At most one error message per second from the main loop
    const unsigned long ErrorLogIntervalMs = 1000UL;
    unsigned long s_lastErrorLog = 0;

    // Measures how long the passes of the main loop take
    class LoopTimer
    {
        public:
            void Restart(unsigned long now)
            {
                *this = LoopTimer();
                _last = now;
            }

            // Call it once per pass. Reports every 1000 passes.
            void Measure()
            {
                unsigned long now = millis();
                unsigned long duration = now - _last;
                _last = now;

                _max = std::max(_max, duration);
                _min = std::min(_min, duration);
                _sum += duration;
                _count++;

                if(_count == PassesPerReport)
                    report(now);
            }

        private:
            static const int PassesPerReport = 1000;

            unsigned long _last = 0;
            unsigned long _max = 0;
            unsigned long _min = ULONG_MAX;
            unsigned long _sum = 0;
            int _count = 0;

            void report(unsigned long now)
            {
                _radio.LoopTime = (float)_sum / (float)_count;
                Serial.printf("Looptime: Avg: %f   Min: %lu  Max: %lu \r\n", _radio.LoopTime, _min, _max);
                Restart(now);
            }
    };

    LoopTimer s_loopTimer;

    // Restarts the device if the main loop task does not come round in time
    void configureWatchdog(uint32_t timeoutMs)
    {
        esp_task_wdt_config_t config = {};
        config.timeout_ms = timeoutMs;
        config.idle_core_mask = (1 << 0);
        config.trigger_panic = true;

        if(esp_task_wdt_reconfigure(&config) != ESP_OK)
            pmLogging.LogLn("Could not configure the watchdog");
    }

    // Firmware updates over the air need a password. After pmCommonLib.Setup().
    void protectOta()
    {
        bool otaProtected = false;

#ifdef PMCOMMONLIB_HAS_SECURITY
        // The library hands its password to the OTA service itself
        otaProtected = pmCommonLib.Security.Enabled();
#endif

#ifdef OTA_PASSWORD
        if(!otaProtected)
        {
            ArduinoOTA.setPassword(OTA_PASSWORD);
            otaProtected = true;
        }
#endif

        if(!otaProtected)
            pmLogging.LogLn("WARNING: no OTA password set, anyone in the network can flash this device (see include/secrets.example.h)");
    }

    void setupLibrary()
    {
        // Newer pmCommonLib versions protect web interface, WebSerial, OTA and
        // the WiFi setup access point with one device password. Set it before
        // Setup(), which may already open the access point.
#if defined(PMCOMMONLIB_HAS_SECURITY) && defined(ADMIN_PASSWORD)
        pmCommonLib.Security.SetDefaultCredentials("admin", ADMIN_PASSWORD);
#endif

        // The debug page of the library wants to know what is connected. Before
        // Setup(), which finds out whether this is a start in debug mode.
        RegisterDebugHardware();

        // Clock button 7 latched: this start is a start in debug mode
        SetupDebugSwitch();

        pmCommonLib.Setup();
        pmCommonLib.MQTTConnector.ConfigureDevice(Config::DEVICE_NAME, Config::MANUFACTURER, Config::MODEL);

        protectOta();
    }

    void setupRadio()
    {
#ifdef PMCOMMONLIB_HAS_DEBUG
        // Debug mode (from the debug page for one start, or as long as clock
        // button 7 is latched): the radio itself stays off, the library owns
        // buses and pins.
        if(pmCommonLib.Debug.Active())
        {
            pmCommonLib.Debug.StartHardware();
            _radio.SetupDebugMode();
            return;
        }
#endif

        _radio.Setup();

        if(_radio.OTAOnly)
            pmCommonLib.OTAHandler.OTAOnly = true;
    }

    void logLoopError(const std::exception &e)
    {
        unsigned long now = millis();
        if(now - s_lastErrorLog <= ErrorLogIntervalMs)
            return;

        s_lastErrorLog = now;
        pmLogging.LogLn("Error in main loop: " + String(e.what()));
    }
}

void setup()
{
    setCpuFrequencyMhz(Config::CPU_FREQUENCY_MHZ);

    Serial.begin(115200);

    pmLogging.LogLn("Hello world!");

    // setup() runs in the loop task, which is not fed before the first loop()
    configureWatchdog(SetupWatchdogMs);
    enableLoopWDT();

    try
    {
        setupLibrary();
        setupRadio();
    }
    catch(const std::exception &e)
    {
        pmLogging.LogLn("Setup failed: " + String(e.what()));
    }

    s_loopTimer.Restart(millis());
    configureWatchdog(Config::LOOP_WATCHDOG_MS);
}

void loop()
{
    s_loopTimer.Measure();

    try
    {
        // Restarts the radio when clock button 7 changed its position
        WatchDebugSwitch();

#ifdef PMCOMMONLIB_HAS_DEBUG
        // In debug mode the radio's own loop does nothing but hand over work
        if(pmCommonLib.Debug.Active())
            pmCommonLib.Debug.Loop();
#endif

        _radio.Loop();
    }
    catch(const std::exception &e)
    {
        // Keep running, but say what went wrong
        logLoopError(e);
    }
}
