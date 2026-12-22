#include "clock.hpp"
#include "pins.h"
#include <radio_logic.h>

static const char *TimeZoneSpec = "CET-1CEST,M3.5.0,M10.5.0/3";

Clock::Clock(TwoWire &wire) : i2cdevice(&wire, I2CAddress::REAL_TIME_CLOCK)
{
    setenv("TZ", TimeZoneSpec, 1);
    tzset();

    _ce = new Timezone(CEST, CET);

    _active = isActive();

    if(!_active)
    {
        pmLogging.LogLn("RTC not found, using the system clock");
        return;
    }

    _rtc.begin();
}

void Clock::StartNTP()
{
    pmLogging.LogLn("Starting NTP time sync");
    configTzTime(TimeZoneSpec, "ptbtime1.ptb.de", "ptbtime2.ptb.de", "ptbtime3.ptb.de");
}

bool Clock::SystemTimeValid()
{
    return RadioLogic::PlausibleTime(time(nullptr));
}

bool Clock::SetFromSystemTime()
{
    if(!SystemTimeValid())
    {
        pmLogging.LogLn("System time is not set, RTC left unchanged");
        return false;
    }

    _timeset = true;

    if(!_active)
        return true;

    // The RTC runs in UTC
    _rtc.set(time(nullptr));

    pmLogging.LogLn("RTC set to " + GetDateTimeString());
    return true;
}

void Clock::DisplayInfo()
{
    pmLogging.LogLn(String("Clock active = ") + (_active ? "YES" : "NO"));
    pmLogging.LogLn(String("Clock set by NTP = ") + (_timeset ? "YES" : "NO"));
    pmLogging.LogLn("Current date = " + GetDateTimeString());
}

String Clock::FormatTime(time_t localtime, bool seconds)
{
    return FormatDateTime(year(localtime), month(localtime), day(localtime), hour(localtime), minute(localtime), second(localtime), seconds);
}

String Clock::FormatDateTime(int year, int month, int day, int hour, int minute, int seconds, bool showseconds)
{
    char buf[24];

    if(showseconds)
        snprintf(buf, sizeof(buf), "%02d.%02d.%04d %02d:%02d:%02d", day, month, year, hour, minute, seconds);
    else
        snprintf(buf, sizeof(buf), "%02d.%02d.%04d %02d:%02d", day, month, year, hour, minute);

    return String(buf);
}

String Clock::GetDateTimeString(bool seconds)
{
    time_t utc = _active ? _rtc.get() : time(nullptr);

    return FormatTime(_ce->toLocal(utc), seconds);
}
