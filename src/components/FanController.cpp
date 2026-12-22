#include "FanController.hpp"

void FanController::Begin(int pin)
{
    pwmpin = pin;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    pmLogging.LogLn("PWM fan sucessfully initialized.");
}

void FanController::StartFan()
{
    if(pwmpin < 0 || FanState)
        return;

    pmLogging.LogLn("Start fan ...");
    digitalWrite(pwmpin, HIGH);
    FanState = true;
}

void FanController::StopFan()
{
    if(pwmpin < 0 || !FanState)
        return;

    pmLogging.LogLn("Stop fan ...");
    digitalWrite(pwmpin, LOW);
    FanState = false;
}
