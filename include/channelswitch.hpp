#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "PCF8574.h"
#include "pmCommonLib.hpp"

class ChannelSwitch : i2cdevice
{
    private:

        bool _running = false;
        PCF8574 *_relais = nullptr;

        const uint8_t offval = HIGH;
        const uint8_t onval = LOW;
    public:
        ChannelSwitch(TwoWire *twowire, uint8_t adr_relais);

        void SetChannel(uint8_t i);
        void TurnAllOff();
};