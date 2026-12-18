#include "buttonpanel.hpp"

ButtonPanel::ButtonPanel(const char *name, uint8_t repeatMask) : _bank(40, repeatMask), _name(name)
{
}

void ButtonPanel::Setup(TwoWire *twowire, uint8_t adr)
{
    i2cdevice::Setup(twowire, adr);

    if(!isActive())
    {
        pmLogging.LogLn(String(_name) + " not found!");
        return;
    }

    pmLogging.LogLn("Initializing " + String(_name));

    _pcf = new PCF8574(twowire, adr);

    _pcf->pinMode(P0, INPUT);
    _pcf->pinMode(P1, INPUT);
    _pcf->pinMode(P2, INPUT);
    _pcf->pinMode(P3, INPUT);
    _pcf->pinMode(P4, INPUT);
    _pcf->pinMode(P5, INPUT);
    _pcf->pinMode(P6, INPUT);
    _pcf->pinMode(P7, INPUT);

    _pcf->begin();

    _lastRead = millis();
}

bool ButtonPanel::IsActive()
{
    return isActive() && _pcf != nullptr;
}

uint8_t ButtonPanel::ReadRaw()
{
    if(!IsActive())
        return 0;

    PCF8574::DigitalInput input = _pcf->digitalReadAll();

    uint8_t mask = 0;
    if(input.p0 == 0) mask |= 0x01;
    if(input.p1 == 0) mask |= 0x02;
    if(input.p2 == 0) mask |= 0x04;
    if(input.p3 == 0) mask |= 0x08;
    if(input.p4 == 0) mask |= 0x10;
    if(input.p5 == 0) mask |= 0x20;
    if(input.p6 == 0) mask |= 0x40;
    if(input.p7 == 0) mask |= 0x80;

    return mask;
}

uint8_t ButtonPanel::Loop()
{
    if(!IsActive())
        return 0;

    unsigned long now = millis();
    if(now - _lastRead < PollIntervalMs)
        return 0;
    _lastRead = now;

    return _bank.Update(ReadRaw(), now);
}
