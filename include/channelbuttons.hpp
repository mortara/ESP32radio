#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "PCF8574.h"
#include "pmCommonLib.hpp"

class ChannelButtons : i2cdevice
{
    private:
        PCF8574 *_pcf8754 = nullptr;

        unsigned long _lastRead = 0;
        int currentchannel = 0;
    public:
        ChannelButtons(TwoWire* twowire, uint8_t adr);
        int Loop();

};