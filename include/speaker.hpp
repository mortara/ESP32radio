#include <Arduino.h>
#include "pmCommonLib.hpp"

#ifndef SPEAKER_H
#define SPEAKER_H

class Speaker
{
    private:
        int _relaispin = 0;
        bool _onoff = false;
    public:
        Speaker(int pin);

        void TurnOn();
        void TurnOff();
        void Toggle();
        bool IsOn() { return _onoff; }
};

#endif
