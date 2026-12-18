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

        int SW_OLD = 0;
        
        unsigned long _lastread = 0;
        bool running = false;

    public:
        void Setup(uint8_t cw, uint8_t ccw, uint8_t sw);
        void Loop();
        bool SwitchPressed = false;
        int64_t GetCounter();
};

extern RotaryEncoderClass RotaryEncoder;

#endif