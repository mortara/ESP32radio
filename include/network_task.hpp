// The network task: runs the library (WiFi, MQTT, OTA, web server) and
// everything that is posted to NetQueue, sets the clock from the internet and
// switches the power saving of the WiFi.

#ifndef NETWORK_TASK_H
#define NETWORK_TASK_H

#include <Arduino.h>
#include <atomic>
#include <functional>
#include "commands.hpp"

class NetworkTask
{
    public:
        // Everything the task needs to know from or tell to the radio. The
        // functions run in the network task.
        struct Hooks
        {
            // A command was typed into the web console
            std::function<void(Command)> onCommand;
            // The system time is right: after start, once a day and on request
            std::function<void()> onTimeSync;
            // Data is streaming, the WiFi needs its full rate
            std::function<bool()> streaming;
        };

        void Start(const Hooks &hooks);

        // Can be called from any task
        void RequestTimeSync() { _timeSyncRequested = true; }

    private:
        static const unsigned long TimeSyncIntervalMs = 24UL * 60UL * 60UL * 1000UL;
        static const unsigned long SleepCheckIntervalMs = 1000UL;
        // A new connection settles for this long before the power is saved
        static const unsigned long WifiSettleMs = 5000UL;

        Hooks _hooks;
        TaskHandle_t _task = nullptr;

        std::atomic<bool> _timeSyncRequested{true};     // true: sync right after boot
        bool _ntpStarted = false;
        unsigned long _lastTimeSync = 0;

        unsigned long _lastSleepCheck = 0;
        unsigned long _wifiUpSince = 0;
        bool _wifiWasUp = false;

        static void entry(void *self);
        void run();
        void readWebConsole();
        void syncTime();
        void saveWifiPower();
        bool wantModemSleep() const;
};

#endif
