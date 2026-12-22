#include <Arduino.h>
#include <Wire.h>
#include "port_expander.hpp"

#ifndef PRESELECTLEDS_H
#define PRESELECTLEDS_H

// The LEDs of the preset buttons
class PreselectLeds
{
    private:
        PortExpander _expander;

    public:
        PreselectLeds(TwoWire *twowire, uint8_t adr);

        // Lights the LED of a preset (0..7) and no other
        void Show(uint8_t preset);
        void AllOff();
};

#endif
