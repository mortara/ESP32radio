#include <Arduino.h>
#include "pmCommonLib.hpp"

#ifndef DACINDICATOR_H
#define DACINDICATOR_H

// Analog panel meter driven by a PWM output (the ESP32-S3 has no DAC).
// With pin -1 the meter is not connected and only the value is tracked.
class DACIndicator
{
    private:
        uint16_t _max = 255;
        uint16_t _min = 0;
        uint16_t _current = 0;
        uint8_t _duty = 0;
        int _pin = -1;
        bool _attached = false;

        void write();

    public:
        void Setup(int pwmpin, uint16_t minvalue, uint16_t maxvalue, uint16_t startvalue);
        void SetValue(uint16_t val);
        void SetRange(uint16_t min, uint16_t max);
        void DisplayInfo();
};

extern DACIndicator FrequencyIndicator;
extern DACIndicator SignalIndicator;


#endif
