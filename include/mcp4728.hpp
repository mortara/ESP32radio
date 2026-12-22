#include <Arduino.h>
#include <Wire.h>

#ifndef MCP4728_H
#define MCP4728_H

// MCP4728: 4 channel 12 bit DAC on I2C. It drives the analog meters, see
// dacindicator.hpp. Only the outputs are written, never the EEPROM of the chip.
class MCP4728
{
    private:
        TwoWire *_wire = nullptr;
        uint8_t _address = 0;
        bool _active = false;
        bool _failing = false;

    public:
        // Looks for the chip on the bus. False when it does not answer.
        bool Begin(TwoWire *wire, uint8_t address);

        bool Active() const { return _active; }

        // Sets the output of a channel (0 = A .. 3 = D) to value / 4095 of
        // the supply voltage. False when the chip did not take it.
        bool Write(uint8_t channel, uint16_t value);
};

extern MCP4728 MeterDac;

#endif
