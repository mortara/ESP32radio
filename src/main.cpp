#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <ArduinoOTA.h>
#include <esp_task_wdt.h>
#include "radio.hpp"
#include "pmCommonLib.hpp"
#include "debughardware.hpp"

// Optional, not in git: see include/secrets.example.h
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// The main loop drives all displays, buttons and the tuner
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

unsigned long _lastLoop = 0;

unsigned long _loopTimeMax = 0;
unsigned long _loopTimeMin = 9999999;
unsigned long _loopTimeSum = 0;
int _loopTimeCount = 0;
const int _loopsToCount = 1000;

unsigned long _lastErrorLog = 0;

// Starting up takes a few seconds. If it hangs (a device on the I2C bus that
// does not answer, for example), the radio would sit there with "HELLO!" on
// its display until somebody pulls the plug.
const uint32_t SetupWatchdogMs = 60000;

// Restarts the device if the main loop task does not come round in time
void ConfigureWatchdog(uint32_t timeoutMs)
{
  esp_task_wdt_config_t config = {};
  config.timeout_ms = timeoutMs;
  config.idle_core_mask = (1 << 0);
  config.trigger_panic = true;

  if(esp_task_wdt_reconfigure(&config) != ESP_OK)
    pmLogging.LogLn("Could not configure the watchdog");
}

void setup()
{
  setCpuFrequencyMhz(Config::CPU_FREQUENCY_MHZ);

  Serial.begin(115200);

  pmLogging.LogLn("Hello world!");

  // setup() runs in the loop task, which is not fed before the first loop()
  ConfigureWatchdog(SetupWatchdogMs);
  enableLoopWDT();

  try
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

#ifdef PMCOMMONLIB_HAS_DEBUG
    // Debug mode (from the debug page for one start, or as long as clock
    // button 7 is latched): the radio
    // itself stays off, the library owns buses and pins.
    if(pmCommonLib.Debug.Active())
    {
      pmCommonLib.Debug.StartHardware();
      _radio.SetupDebugMode();
    }
    else
#endif
    {
      _radio.Setup();

      if(_radio.OTAOnly)
        pmCommonLib.OTAHandler.OTAOnly = true;
    }
  }
  catch(const std::exception& e)
  {
    pmLogging.LogLn("Setup failed: " + String(e.what()));
  }

  _lastLoop = millis();
  ConfigureWatchdog(Config::LOOP_WATCHDOG_MS);
}

void MeasureLoopTime()
{
    unsigned long now = millis();
    unsigned long looptime = now - _lastLoop;
    _lastLoop = now;

    if(looptime > _loopTimeMax)
      _loopTimeMax = looptime;

    if(looptime < _loopTimeMin)
      _loopTimeMin = looptime;

    _loopTimeSum += looptime;
    _loopTimeCount++;

    if(_loopTimeCount == _loopsToCount)
    {
      _radio.LoopTime = (float)_loopTimeSum / (float)_loopTimeCount;
      Serial.printf("Looptime: Avg: %f   Min: %lu  Max: %lu \r\n", _radio.LoopTime, _loopTimeMin, _loopTimeMax);

      _loopTimeCount = 0;
      _loopTimeSum = 0;
      _loopTimeMax = 0;
      _loopTimeMin = 9999999;
    }
}

// Main
void loop()
{
  MeasureLoopTime();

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
  catch(const std::exception& e)
  {
    // Keep running, but say what went wrong (at most once per second)
    unsigned long now = millis();
    if(now - _lastErrorLog > 1000UL)
    {
      _lastErrorLog = now;
      pmLogging.LogLn("Error in main loop: " + String(e.what()));
    }
  }
}
