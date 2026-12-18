#include <Arduino.h>
#include "buttonpanel.hpp"

#ifndef CLOCKBUTTONS_H
#define CLOCKBUTTONS_H

class ClockButtons
{
    private:
        ButtonPanel _panel{"clock buttons"};

    public:
        ClockButtons(TwoWire* twowire, uint8_t adr);
        void DisplayInfo();

        // Button (1..8) that is down right now, 0 if none. Not debounced;
        // used at boot to detect the "OTA only" key.
        int ReadButton();

        // Returns 1..8 once when a button is pressed, 0 otherwise
        int Loop();
};

#endif
