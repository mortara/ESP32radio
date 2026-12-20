#include "channelswitch.hpp"

ChannelSwitch::ChannelSwitch(TwoWire* twowire, uint8_t adr) : i2cdevice(twowire, adr)
{
    if(!isActive())
    {
        pmLogging.LogLn("Channel switch not found");
        _running = false;
        return;
    }

    pmLogging.LogLn("Initializing Channel switcher");

    _relais = new PCF8574(twowire,adr);
    _relais->begin();
    _running = true;

    _relais->pinMode(P0, OUTPUT, offval);
    _relais->pinMode(P1, OUTPUT, offval);
    _relais->pinMode(P2, OUTPUT, offval);
    _relais->pinMode(P3, OUTPUT, offval);
    _relais->pinMode(P4, OUTPUT, offval);
    _relais->pinMode(P5, OUTPUT, offval);
    _relais->pinMode(P6, OUTPUT, offval);
    _relais->pinMode(P7, OUTPUT, offval);
}

void ChannelSwitch::TurnAllOff()
{
    pmLogging.LogLn("Turn off all input channels");
    if(!_running)
        return;

    _channel = 0;
    _antenna = false;
    write();
}

void ChannelSwitch::SetChannel(uint8_t channel)
{
    pmLogging.LogLn("Switching to channel " + String(channel));

    if(!_running)
    {
        pmLogging.LogLn("ERROR: relais module NOT started!");
        return;
    }

    _channel = channel;
    write();
}

void ChannelSwitch::SetAntenna(bool on)
{
    if(!_running || on == _antenna)
        return;

    pmLogging.LogLn(on ? "Wire antenna on" : "Wire antenna off");

    _antenna = on;
    write();
}

// Writes the sound channel and the antenna relay in one go
void ChannelSwitch::write()
{
    uint8_t outputs = RadioLogic::RelayOutputs(_channel, _antenna);

    PCF8574::DigitalInput digitalInput;

    digitalInput.p0 = (outputs & 0x01) ? onval : offval;
    digitalInput.p1 = (outputs & 0x02) ? onval : offval;
    digitalInput.p2 = (outputs & 0x04) ? onval : offval;
    digitalInput.p3 = (outputs & 0x08) ? onval : offval;
    digitalInput.p4 = (outputs & 0x10) ? onval : offval;
    digitalInput.p5 = (outputs & 0x20) ? onval : offval;
    digitalInput.p6 = (outputs & 0x40) ? onval : offval;
    digitalInput.p7 = (outputs & 0x80) ? onval : offval;

    _relais->digitalWriteAll(digitalInput);
}