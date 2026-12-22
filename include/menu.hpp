#include <Arduino.h>
#include "temperature_sensor.hpp"
#include "power_sensor.hpp"
#include "pmCommonLib.hpp"

#ifndef MENU_H
#define MENU_H

// Pages with general information that a player shows in turn on the clock display
class MenuClass
{
    public:
        static const int InfoPages = 3;

        // Text of a page (0 .. InfoPages - 1)
        String GetInfoPage(int page);
};

extern MenuClass Menu;

#endif
