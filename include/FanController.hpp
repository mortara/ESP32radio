#include <Arduino.h>
#include "pmCommonLib.hpp"

#ifndef FANCONTROLLER_H
#define FANCONTROLLER_H

class FanController
{
    private:
        int _pin = -1;
        bool _running = false;

    public:
        void Begin(int pin);
        void StartFan();
        void StopFan();
        bool IsRunning() const { return _running; }
};

#endif
