#include "rotary_encoder.hpp"

void RotaryEncoderClass::Setup(uint8_t cw, uint8_t ccw, uint8_t sw)
{
    _sw = sw;

    encoder.attachSingleEdge(cw, ccw);
    encoder.setCount(0);
    pinMode(_sw, INPUT);
    _lastSwitchLevel = digitalRead(_sw);
    _lastread = millis();
    pmLogging.LogLn("Rotary encoder started");
    running = true;
}

int64_t RotaryEncoderClass::GetCounter()
{
    if(!running)
        return 0;

    return encoder.getCount();
}

void RotaryEncoderClass::Loop()
{
    if(!running)
        return;

    unsigned long now = millis();

    if(now - _lastread < SwitchPollMs)
        return;
    _lastread = now;

    // A press stays noted until somebody takes it
    int level = digitalRead(_sw);
    if(level == LOW && _lastSwitchLevel != LOW)
        _switchPressed = true;

    _lastSwitchLevel = level;
}

bool RotaryEncoderClass::TakeSwitchPress()
{
    bool pressed = _switchPressed;
    _switchPressed = false;
    return pressed;
}

RotaryEncoderClass RotaryEncoder;
