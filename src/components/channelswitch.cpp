#include "channelswitch.hpp"
#include <radio_logic.h>

ChannelSwitch::ChannelSwitch(TwoWire *twowire, uint8_t adr)
{
    // The relais switch on with a low level. All off, they may still be on
    // from before a restart.
    _relais.BeginOutputs(twowire, adr, "Channel switch", HIGH);
}

void ChannelSwitch::SetChannel(uint8_t channel)
{
    pmLogging.LogLn("Switching to channel " + String(channel));

    if(!_relais.IsActive())
    {
        pmLogging.LogLn("ERROR: relais module NOT started!");
        return;
    }

    _channel = channel;
    write();
}

void ChannelSwitch::SetAntenna(bool on)
{
    if(!_relais.IsActive() || on == _antenna)
        return;

    pmLogging.LogLn(on ? "Wire antenna on" : "Wire antenna off");

    _antenna = on;
    write();
}

// Writes the sound channel and the antenna relay in one go
void ChannelSwitch::write()
{
    _relais.Write((uint8_t)~RadioLogic::RelayOutputs(_channel, _antenna));
}
