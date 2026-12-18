#include <Arduino.h>
#include "buttonpanel.hpp"

#ifndef PRESELECTBUTTONS_H
#define PRESELECTBUTTONS_H

class PreselectButtons
{
    private:
        ButtonPanel _panel{"preselect buttons"};

    public:
        PreselectButtons(TwoWire* twowire, uint8_t adr);

        // Returns 1..8 once when a preset button is pressed, 0 otherwise
        int Loop();
};

#endif
