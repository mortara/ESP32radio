#include "network_task.hpp"
#include "clock.hpp"
#include "mqtt_state.hpp"
#include "pins.h"
#include "pmCommonLib.hpp"
#include "taskqueue.hpp"

void NetworkTask::Start(const Hooks &hooks)
{
    Serial.println("Starting network task...");

    _hooks = hooks;

    xTaskCreatePinnedToCore(
        entry,        /* Function to implement the task */
        "Network",    /* Name of the task */
        16384,        /* Stack size in bytes */
        this,         /* Task input parameter */
        1,            /* Priority of the task */
        &_task,       /* Task handle. */
        0);           /* Core where the task should run */
}

void NetworkTask::entry(void *self)
{
    static_cast<NetworkTask *>(self)->run();
}

void NetworkTask::run()
{
    pmCommonLib.Start();

    for(;;)
    {
        pmCommonLib.Loop();
        Mqtt::NetLoop();
        NetQueue.Drain();

        readWebConsole();
        syncTime();
        saveWifiPower();

        delay(10);
    }
}

void NetworkTask::readWebConsole()
{
    Command cmd = CommandFromChar(pmCommonLib.WebSerial.GetInput());
    if(cmd != Command::None)
        _hooks.onCommand(cmd);
}

void NetworkTask::syncTime()
{
    if(WiFi.status() != WL_CONNECTED)
        return;

    if(!_ntpStarted)
    {
        Clock::StartNTP();
        _ntpStarted = true;
    }

    if(!Clock::SystemTimeValid())
        return;

    unsigned long now = millis();
    if(!_timeSyncRequested && now - _lastTimeSync <= TimeSyncIntervalMs)
        return;

    _timeSyncRequested = false;
    _lastTimeSync = now;
    _hooks.onTimeSync();
}

// The library connects with modem sleep off, because a sleeping receiver can
// miss the handshake. Once the connection stands, sleep is switched on unless
// something needs the full data rate.
void NetworkTask::saveWifiPower()
{
    unsigned long now = millis();
    if(now - _lastSleepCheck < SleepCheckIntervalMs)
        return;
    _lastSleepCheck = now;

    bool up = WiFi.status() == WL_CONNECTED;
    if(up && !_wifiWasUp)
        _wifiUpSince = now;
    _wifiWasUp = up;

    if(!up || now - _wifiUpSince < WifiSettleMs)
        return;

    // Ask the driver instead of remembering: a reconnect resets the mode
    bool want = wantModemSleep();
    bool sleeping = WiFi.getSleep() != WIFI_PS_NONE;
    if(want == sleeping)
        return;

    WiFi.setSleep(want);
    pmLogging.LogLn(want ? "WiFi modem sleep on" : "WiFi modem sleep off");
}

bool NetworkTask::wantModemSleep() const
{
    if(!Config::WIFI_MODEM_SLEEP || pmCommonLib.OTAHandler.OTAOnly)
        return false;

    return Config::WIFI_MODEM_SLEEP_WHILE_STREAMING || !_hooks.streaming();
}
