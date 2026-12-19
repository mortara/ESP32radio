#include "dacindicator.hpp"
#include "mcp4728.hpp"
#include "pins.h"
#include <radio_logic.h>

namespace
{
    // Meter test: -1 = off, otherwise the position all meters are held at
    // (0 = start, 1 = middle, 2 = end of the scale)
    int8_t s_testStep = -1;
}

// The other end of the tuning meter. Not a meter itself, always the same value.
static DACIndicator s_tuningZero;

void DACIndicator::Setup(const char *name, int channel, int32_t minvalue, int32_t maxvalue, int32_t startvalue, uint16_t dacStart, uint16_t dacEnd)
{
    _name = name;
    _channel = (int8_t)channel;
    _max = maxvalue;
    _min = minvalue;
    _current = startvalue;
    _dacStart = dacStart;
    _dacEnd = dacEnd;
    _written = false;

    Update();
}

void DACIndicator::Update()
{
    int32_t dac;
    if(s_testStep >= 0)
        dac = RadioLogic::ScaleToRange(s_testStep, 0, 2, _dacStart, _dacEnd);
    else if(_points != nullptr)
        dac = RadioLogic::ScaleAlongPoints(_current, _points, _pointCount);
    else
        dac = RadioLogic::ScaleToRange(_current, _min, _max, _dacStart, _dacEnd);

    if(_written && dac == _dac)
        return;

    _dac = (uint16_t)dac;

    // A failed write is repeated with the next value
    _written = _channel >= 0 && MeterDac.Write((uint8_t)_channel, _dac);
}

void DACIndicator::SetValue(int32_t value)
{
    _current = value;
    Update();
}

void DACIndicator::SetRange(int32_t min, int32_t max)
{
    _max = max;
    _min = min;
    _points = nullptr;
    Update();
}

void DACIndicator::SetScale(const RadioLogic::ScalePoint *points, size_t count)
{
    if(points == nullptr || count == 0)
        return;

    _points = points;
    _pointCount = count;
    _min = points[0].value;
    _max = points[count - 1].value;
    Update();
}

void DACIndicator::DisplayInfo()
{
    pmLogging.LogLn(String(_name) + " meter: channel " + String(_channel) + " Min: " + String(_min) + " Max: " + String(_max) + " Cur: " + String(_current) + " => DAC " + String(_dac) + (_written ? "" : " (not written)"));
}

DACIndicator FrequencyIndicator;
DACIndicator SignalIndicator;
DACIndicator TuningIndicator;

void SetupMeters(TwoWire *bus1, TwoWire *bus2)
{
    if(MeterDac.Begin(bus1, I2CAddress::METER_DAC))
        pmLogging.LogLn("MCP4728 found on I2C bus 1");
    else if(MeterDac.Begin(bus2, I2CAddress::METER_DAC))
        pmLogging.LogLn("MCP4728 found on I2C bus 2");
    else
        pmLogging.LogLn("MCP4728 not found, the meters stay off");

    SignalIndicator.Setup("Signal", Meters::SIGNAL_CHANNEL, 0, 5, 0, Meters::SIGNAL_DAC_START, Meters::SIGNAL_DAC_END);
    // Centre zero: the needle rests in the middle of the scale
    s_tuningZero.Setup("Tuning zero", Meters::TUNING_ZERO_CHANNEL, 0, 1, 0, Meters::TUNING_DAC_ZERO, Meters::TUNING_DAC_ZERO);
    TuningIndicator.Setup("Tuning", Meters::TUNING_CHANNEL, -1, 1, 0, Meters::TUNING_DAC_START, Meters::TUNING_DAC_END);
    FrequencyIndicator.Setup("Frequency", Meters::FREQUENCY_CHANNEL, 8800, 10800, 8800, Meters::FREQUENCY_DAC_START, Meters::FREQUENCY_DAC_END);
}

void MeterTestNext()
{
    static const char *const positions[3] = {"start", "middle", "end"};

    s_testStep = s_testStep >= 2 ? -1 : s_testStep + 1;

    if(s_testStep >= 0)
        pmLogging.LogLn("Meter test: all meters at the " + String(positions[s_testStep]) + " of the scale");
    else
        pmLogging.LogLn("Meter test off");

    s_tuningZero.Update();
    SignalIndicator.Update();
    TuningIndicator.Update();
    FrequencyIndicator.Update();
}

void DisplayMeterInfo()
{
    if(!MeterDac.Active())
        pmLogging.LogLn("MCP4728 not found");

    SignalIndicator.DisplayInfo();
    TuningIndicator.DisplayInfo();
    s_tuningZero.DisplayInfo();
    FrequencyIndicator.DisplayInfo();
}
