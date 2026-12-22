#include "FanController.hpp"

void FanController::Begin(int pin)
{
    _pin = pin;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    pmLogging.LogLn("Fan successfully initialized.");
}

void FanController::StartFan()
{
    if(_pin < 0 || _running)
        return;

    pmLogging.LogLn("Start fan ...");
    digitalWrite(_pin, HIGH);
    _running = true;
}

void FanController::StopFan()
{
    if(_pin < 0 || !_running)
        return;

    pmLogging.LogLn("Stop fan ...");
    digitalWrite(_pin, LOW);
    _running = false;
}
