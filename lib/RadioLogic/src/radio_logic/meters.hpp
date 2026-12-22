// Scales of the analog meters and the protocol of the DAC (MCP4728) that drives them.

#ifndef RADIO_LOGIC_METERS_HPP
#define RADIO_LOGIC_METERS_HPP

#include <stddef.h>
#include <stdint.h>

namespace RadioLogic
{

// Maps value from [minimum, maximum] to [0, maxDuty], clamped at both ends.
inline uint32_t ScaleToDuty(int32_t value, int32_t minimum, int32_t maximum, uint32_t maxDuty)
{
    if (maximum <= minimum || value <= minimum)
        return 0;

    if (value >= maximum)
        return maxDuty;

    return (uint32_t)(((int64_t)(value - minimum) * (int64_t)maxDuty) / (int64_t)(maximum - minimum));
}

// Maps value from [minimum, maximum] to [outStart, outEnd], clamped at both
// ends. outStart may be larger than outEnd, the output then runs backwards.
inline int32_t ScaleToRange(int32_t value, int32_t minimum, int32_t maximum, int32_t outStart, int32_t outEnd)
{
    if (maximum <= minimum || value <= minimum)
        return outStart;

    if (value >= maximum)
        return outEnd;

    return outStart + (int32_t)(((int64_t)(value - minimum) * (int64_t)(outEnd - outStart)) / (int64_t)(maximum - minimum));
}

// One mark of a scale: the value printed there and the output that puts the
// needle on it
struct ScalePoint
{
    int32_t value;
    int32_t out;
};

// For scales that are not evenly divided: straight lines from point to point,
// clamped at both ends. The points are sorted by rising value.
inline int32_t ScaleAlongPoints(int32_t value, const ScalePoint *points, size_t count)
{
    if (points == nullptr || count == 0)
        return 0;

    for (size_t i = 1; i < count; i++)
    {
        if (value <= points[i].value)
            return ScaleToRange(value, points[i - 1].value, points[i].value, points[i - 1].out, points[i].out);
    }

    return points[count - 1].out;
}

// ---- MCP4728: 4 channel 12 bit DAC that drives the analog meters ----------

static const uint16_t Mcp4728MaxValue = 4095;
static const uint8_t Mcp4728Channels = 4;

// The three bytes of a "multi-write" command, which sets the output of one
// channel (0 = A .. 3 = D) at once and leaves the EEPROM of the chip alone.
// Reference is the supply voltage, so the output runs from 0 V to VDD.
inline void Mcp4728MultiWrite(uint8_t channel, uint16_t value, uint8_t out[3])
{
    if (value > Mcp4728MaxValue)
        value = Mcp4728MaxValue;

    // 0 1 0 0 0 DAC1 DAC0 UDAC, UDAC = 0: the output follows without LDAC
    out[0] = (uint8_t)(0x40 | ((channel & 0x03) << 1));
    // VREF PD1 PD0 Gx D11..D8: reference VDD, powered up, gain 1
    out[1] = (uint8_t)((value >> 8) & 0x0F);
    out[2] = (uint8_t)(value & 0xFF);
}

} // namespace RadioLogic

#endif
