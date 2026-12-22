#include "port_expander.hpp"

namespace
{
    // The library has one struct member per pin
    uint8_t PCF8574::DigitalInput::*const PinMembers[8] = {
        &PCF8574::DigitalInput::p0, &PCF8574::DigitalInput::p1, &PCF8574::DigitalInput::p2, &PCF8574::DigitalInput::p3,
        &PCF8574::DigitalInput::p4, &PCF8574::DigitalInput::p5, &PCF8574::DigitalInput::p6, &PCF8574::DigitalInput::p7};
}

bool PortExpander::begin(TwoWire *twowire, uint8_t adr, const char *name, uint8_t mode, uint8_t level)
{
    i2cdevice::Setup(twowire, adr);

    if(!isActive())
    {
        pmLogging.LogLn(String(name) + " not found!");
        return false;
    }

    pmLogging.LogLn("Initializing " + String(name));

    _pcf = new PCF8574(twowire, adr);

    // Before begin(), which sends the initial state of the pins to the chip
    for(uint8_t pin = 0; pin < 8; pin++)
        _pcf->pinMode(pin, mode, level);

    _pcf->begin();
    return true;
}

bool PortExpander::BeginInputs(TwoWire *twowire, uint8_t adr, const char *name)
{
    return begin(twowire, adr, name, INPUT, HIGH);
}

bool PortExpander::BeginOutputs(TwoWire *twowire, uint8_t adr, const char *name, uint8_t level)
{
    return begin(twowire, adr, name, OUTPUT, level);
}

bool PortExpander::ReadClosed(uint8_t &closed)
{
    if(!IsActive())
        return false;

    PCF8574::DigitalInput input = _pcf->digitalReadAll();

    uint8_t mask = 0;
    for(uint8_t pin = 0; pin < 8; pin++)
    {
        if(input.*PinMembers[pin] == LOW)
            mask |= (uint8_t)(1 << pin);
    }

    // The library reports all pins low when the chip did not answer. Nobody
    // presses eight buttons at once.
    if(mask == 0xFF)
        return false;

    closed = mask;
    return true;
}

void PortExpander::Write(uint8_t levels)
{
    if(!IsActive())
        return;

    PCF8574::DigitalInput output;
    for(uint8_t pin = 0; pin < 8; pin++)
        output.*PinMembers[pin] = (levels & (1 << pin)) ? HIGH : LOW;

    _pcf->digitalWriteAll(output);
}
