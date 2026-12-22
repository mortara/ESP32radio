// PCF8574 port expander, seen as one byte: bit n stands for pin Pn.

#ifndef PORT_EXPANDER_H
#define PORT_EXPANDER_H

#include <Arduino.h>
#include <Wire.h>
#include "PCF8574.h"
#include "pmCommonLib.hpp"

class PortExpander : i2cdevice
{
    private:
        PCF8574 *_pcf = nullptr;

        bool begin(TwoWire *twowire, uint8_t adr, const char *name, uint8_t mode, uint8_t level);

    public:
        // All pins are inputs for contacts to ground. False if the chip does not
        // answer; everything else does nothing then.
        bool BeginInputs(TwoWire *twowire, uint8_t adr, const char *name);

        // All pins are outputs and start with this level
        bool BeginOutputs(TwoWire *twowire, uint8_t adr, const char *name, uint8_t level);

        bool IsActive() const { return _pcf != nullptr; }

        // Bit set = contact closed (pin low). False if nothing could be read.
        bool ReadClosed(uint8_t &closed);

        // Bit set = pin high
        void Write(uint8_t levels);
};

#endif
