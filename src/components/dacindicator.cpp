#include "dacindicator.hpp"
#include <radio_logic.h>

void DACIndicator::Setup(int pwmpin, uint16_t minvalue, uint16_t maxvalue, uint16_t startvalue)
{
    _max = maxvalue;
    _min = minvalue;
    _pin = pwmpin;
    _current = startvalue;

    if(_pin >= 0)
    {
        pmLogging.LogLn("Initializing meter on pin " + String(_pin));
        _attached = ledcAttach((uint8_t)_pin, 5000, 8);
    }

    write();
}

void DACIndicator::write()
{
    _duty = (uint8_t)RadioLogic::ScaleToDuty(_current, _min, _max, 255);

    if(_attached)
        ledcWrite((uint8_t)_pin, _duty);
}

void DACIndicator::SetValue(uint16_t value)
{
    if(_current == value)
        return;

    _current = value;
    write();
}

void DACIndicator::SetRange(uint16_t min, uint16_t max)
{
    _max = max;
    _min = min;
    write();
}

void DACIndicator::DisplayInfo()
{
    pmLogging.LogLn("Meter pin: " + String(_pin) + " Min: " + String(_min) + " Max: " + String(_max) + " Cur: " + String(_current) + " => " + String(_duty));
}

DACIndicator FrequencyIndicator;
DACIndicator SignalIndicator;
