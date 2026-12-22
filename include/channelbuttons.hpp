#include <Arduino.h>
#include <Wire.h>
#include "port_expander.hpp"

#ifndef CHANNELBUTTONS_H
#define CHANNELBUTTONS_H

// The input buttons LW .. FM, phono and tape. They release each other
// mechanically, the one that is in stays in.
class ChannelButtons
{
    private:
        static const unsigned long PollIntervalMs = 400;

        PortExpander _expander;
        unsigned long _lastRead = 0;
        int _currentChannel = 0;

    public:
        ChannelButtons(TwoWire *twowire, uint8_t adr);

        // Returns 1..8 once when another button is in, 0 otherwise
        int Loop();
};

#endif
