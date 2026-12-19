#include "mcp4728.hpp"
#include "pmCommonLib.hpp"
#include <radio_logic.h>

bool MCP4728::Begin(TwoWire *wire, uint8_t address)
{
    if(wire == nullptr)
        return false;

    wire->beginTransmission(address);
    if(wire->endTransmission() != 0)
        return false;

    _wire = wire;
    _address = address;
    _active = true;
    _failing = false;

    return true;
}

bool MCP4728::Write(uint8_t channel, uint16_t value)
{
    if(!_active || channel >= RadioLogic::Mcp4728Channels)
        return false;

    uint8_t bytes[3];
    RadioLogic::Mcp4728MultiWrite(channel, value, bytes);

    _wire->beginTransmission(_address);
    _wire->write(bytes, sizeof(bytes));
    uint8_t error = _wire->endTransmission();

    // Report a broken connection once, not with every value
    if(error != 0 && !_failing)
        pmLogging.LogLn("MCP4728: write failed, error " + String(error));
    else if(error == 0 && _failing)
        pmLogging.LogLn("MCP4728: answers again");

    _failing = error != 0;

    return error == 0;
}

MCP4728 MeterDac;
