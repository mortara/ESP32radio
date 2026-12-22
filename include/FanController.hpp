#include <Arduino.h>
#include "pmCommonLib.hpp"

#ifndef FANCONTROLLER_H
#define FANCONTROLLER_H

class FanController
{
    private:
        int pwmpin = -1;
    public:
        void Begin(int pin);
        void StartFan();
        void StopFan();
        bool FanState = false;

};

#endif
