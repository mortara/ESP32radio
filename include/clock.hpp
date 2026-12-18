#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <time.h>
#include "pmCommonLib.hpp"
#include <DS3232RTC.h>
#include "Timezone.h"

#ifndef CLOCK_H
#define CLOCK_H

class Clock : i2cdevice
{
    private:
        DS3232RTC _rtc;
        bool _timeset = false;
        bool _active = false;
    
        TimeChangeRule CEST = {"CEST", Last, Sun, Mar, 2, 120};     // Central European Summer Time
        TimeChangeRule CET = {"CET ", Last, Sun, Oct, 3, 60};       // Central European Standard Time
        Timezone *_ce = nullptr;

    public:
        Clock(TwoWire &wire);

        // Starts SNTP. Call once from the network task when WiFi is up.
        static void StartNTP();

        // The system time has been set by SNTP
        static bool SystemTimeValid();

        // Writes the (SNTP synchronized) system time to the RTC
        bool SetFromSystemTime();

        // Formats a local time
        String FormatTime(time_t localtime, bool seconds);

        // Current local time, from the RTC (or the system clock without RTC)
        String GetDateTimeString(bool seconds = true);

        String FormatDateTime(int year, int month, int day, int hour, int minute, int seconds, bool showseconds);

        void DisplayInfo();

};

#endif
