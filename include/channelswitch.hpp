#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "PCF8574.h"
#include "pmCommonLib.hpp"
#include <radio_logic.h>

class ChannelSwitch : i2cdevice
{
    private:

        bool _running = false;
        PCF8574 *_relais = nullptr;

        const uint8_t offval = HIGH;
        const uint8_t onval = LOW;

        uint8_t _channel = 0;
        bool _antenna = false;

        void write();
    public:
        ChannelSwitch(TwoWire *twowire, uint8_t adr_relais);

        void SetChannel(uint8_t i);

        // Connects the wire antenna to the AM input of the tuner (relay on P6)
        void SetAntenna(bool on);

        void TurnAllOff();
};