#include <Arduino.h>
#include "buttonpanel.hpp"
#include "commands.hpp"

#ifndef TUNERBUTTONS_H
#define TUNERBUTTONS_H

class TunerButtonsClass
{
    private:
        // Bits of the buttons on the port expander
        static constexpr uint8_t SavePreset = 0x01;
        static constexpr uint8_t StepDown = 0x02;
        static constexpr uint8_t BigStepDown = 0x04;
        static constexpr uint8_t SeekDown = 0x08;
        static constexpr uint8_t SeekStop = 0x10;
        static constexpr uint8_t SeekUp = 0x20;
        static constexpr uint8_t BigStepUp = 0x40;
        static constexpr uint8_t StepUp = 0x80;

        // Step buttons repeat while held, the seek buttons fire once per press
        static constexpr uint8_t RepeatMask = StepDown | BigStepDown | BigStepUp | StepUp;

        ButtonPanel _panel{"tuner buttons", RepeatMask};
        bool _savePresetHeld = false;

    public:
        void Setup(TwoWire* twowire, uint8_t adr);

        // Returns the command of the button that fired, Command::None otherwise
        Command Loop();

        // The "save preset" switch is held down
        bool SavePresetHeld() const { return _savePresetHeld; }
};

extern TunerButtonsClass TunerButtons;

#endif
