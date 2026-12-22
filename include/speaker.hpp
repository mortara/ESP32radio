#include <Arduino.h>
#include "pmCommonLib.hpp"

#ifndef SPEAKER_H
#define SPEAKER_H

class Speaker
{
    private:
        int _relaisPin;
        bool _onoff = false;
    public:
        explicit Speaker(int pin);

        void TurnOn();
        void TurnOff();
        void Toggle();
        bool IsOn() const { return _onoff; }
};

#endif
