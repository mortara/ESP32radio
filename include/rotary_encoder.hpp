#include <Arduino.h>
#include "pmCommonLib.hpp"
#include <ESP32Encoder.h>

#ifndef ROTARYENCODER_H
#define ROTARYENCODER_H

class RotaryEncoderClass
{
    private:
        ESP32Encoder encoder;
        uint8_t _sw = 0;

        // The button is read this often, which also debounces it
        static const unsigned long SwitchPollMs = 25UL;

        int _lastSwitchLevel = HIGH;    // released (the button pulls to ground)
        bool _switchPressed = false;    // pressed since the last TakeSwitchPress()

        unsigned long _lastread = 0;
        bool running = false;

    public:
        void Setup(uint8_t cw, uint8_t ccw, uint8_t sw);
        void Loop();
        // True once for every press of the button
        bool TakeSwitchPress();
        int64_t GetCounter();
};

extern RotaryEncoderClass RotaryEncoder;

#endif
