#include <Arduino.h>
#include <Wire.h>
#include "port_expander.hpp"

#ifndef CHANNELSWITCH_H
#define CHANNELSWITCH_H

// The channel relais: which source is connected to the amplifier, and the
// relay of the wire antenna. See RadioLogic::RelayOutputs().
class ChannelSwitch
{
    private:
        PortExpander _relais;

        uint8_t _channel = 0;
        bool _antenna = false;

        void write();

    public:
        ChannelSwitch(TwoWire *twowire, uint8_t adr);

        void SetChannel(uint8_t channel);

        // Connects the wire antenna to the AM input of the tuner (relay on P6)
        void SetAntenna(bool on);
};

#endif
