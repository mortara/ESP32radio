#include "buttonpanel.hpp"

ButtonPanel::ButtonPanel(const char *name, uint8_t repeatMask) : _bank(40, repeatMask), _name(name)
{
}

void ButtonPanel::Setup(TwoWire *twowire, uint8_t adr)
{
    if(_expander.BeginInputs(twowire, adr, _name))
        _lastRead = millis();
}

uint8_t ButtonPanel::ReadRaw()
{
    uint8_t down = 0;
    return _expander.ReadClosed(down) ? down : 0;
}

uint8_t ButtonPanel::Loop()
{
    if(!IsActive())
        return 0;

    unsigned long now = millis();
    if(now - _lastRead < PollIntervalMs)
        return 0;
    _lastRead = now;

    // A read that failed says nothing about the buttons
    uint8_t down = 0;
    if(!_expander.ReadClosed(down))
        return 0;

    return _bank.Update(down, now);
}
