#include "channelbuttons.hpp"
#include <radio_logic.h>

ChannelButtons::ChannelButtons(TwoWire *twowire, uint8_t adr)
{
    if(_expander.BeginInputs(twowire, adr, "channel buttons"))
        _lastRead = millis();
}

int ChannelButtons::Loop()
{
    unsigned long now = millis();
    if(now - _lastRead < PollIntervalMs)
        return 0;
    _lastRead = now;

    uint8_t closed = 0;
    if(!_expander.ReadClosed(closed))
        return 0;

    int channel = RadioLogic::LowestBit(closed) + 1;
    if(channel == _currentChannel)
        return 0;

    pmLogging.LogLn("Channel button switched from " + String(_currentChannel) + " to " + String(channel));
    _currentChannel = channel;
    return channel;
}
