#include <Arduino.h>
#include "buttonpanel.hpp"
#include "commands.hpp"

#ifndef TUNERBUTTONS_h
#define TUNERBUTTONS_h

class TunerButtonsClass
{
    private:
        // Step buttons repeat while held, the seek buttons fire once per press
        static const uint8_t RepeatMask = 0x02 | 0x04 | 0x40 | 0x80;

        ButtonPanel _panel{"tuner buttons", RepeatMask};

    public:
        void Setup(TwoWire* twowire, uint8_t adr);

        // Returns the command of the button that fired, Command::None otherwise
        Command Loop();

        // The "save preset" switch is held down
        bool SavePresetButtonPressed = false;
};

extern TunerButtonsClass TunerButtons;

#endif
