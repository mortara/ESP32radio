// Frequencies, channel rasters and the AM antenna circuit of the tuner.

#ifndef RADIO_LOGIC_TUNING_HPP
#define RADIO_LOGIC_TUNING_HPP

#include <stdint.h>

namespace RadioLogic
{

// Wraps a frequency into a band. Leaving the band on one side continues on
// the other side.
inline uint16_t WrapFrequency(int32_t freq, uint16_t minimum, uint16_t maximum)
{
    if (maximum <= minimum)
        return minimum;

    int32_t width = (int32_t)maximum - (int32_t)minimum;

    while (freq < minimum)
        freq += width;

    while (freq > maximum)
        freq -= width;

    return (uint16_t)freq;
}

// Moves a frequency to the nearest channel of a raster (multiples of spacing)
// that lies inside the band. The station search of the tuner chip steps in
// units of the raster, so it has to start on it.
inline uint16_t SnapToRaster(uint16_t freq, uint16_t spacing, uint16_t minimum, uint16_t maximum)
{
    if (spacing <= 1)
        return freq;

    int32_t snapped = (((int32_t)freq + spacing / 2) / spacing) * spacing;

    if (snapped < minimum)
        snapped += spacing;
    if (snapped > maximum)
        snapped -= spacing;

    // Band narrower than the raster: leave the frequency alone
    if (snapped < minimum || snapped > maximum)
        return freq;

    return (uint16_t)snapped;
}

// Steps a frequency along a raster (multiples of spacing). From a frequency
// between two channels the first step goes to the neighbouring channel in the
// direction of the step. The result can lie outside the band.
inline int32_t StepOnRaster(uint16_t freq, uint16_t spacing, int32_t steps)
{
    if (spacing <= 1 || steps == 0)
        return (int32_t)freq + steps * (int32_t)spacing;

    int32_t below = ((int32_t)freq / spacing) * spacing;
    if (below == freq)
        return below + steps * (int32_t)spacing;

    // Up: the channel below counts as the start. Down: the one above.
    int32_t start = steps > 0 ? below : below + spacing;
    return start + steps * (int32_t)spacing;
}

// Steps of the dial for a number of clicks of the encoder since the last look:
// turning faster makes bigger steps, but every movement counts.
inline int32_t DialSteps(int32_t clicks)
{
    int32_t steps = clicks / 5;
    if (steps != 0 || clicks == 0)
        return steps;

    return clicks > 0 ? 1 : -1;
}

// Capacitance in fF of the antenna tuning capacitor of the Si473x on AM, from
// the value the chip reports (READANTCAP): 95 fF per step plus 7 pF.
inline uint32_t AntennaCapacitance(uint16_t antcap)
{
    return 95u * antcap + 7000u;
}

// Inductance in uH that resonates with a capacitance (in fF) at a frequency
// (in kHz): L = 1 / ((2 pi f)^2 C). With the tuning capacitor the chip has
// chosen for a station this is the inductance of the antenna coil. Stray
// capacitance the chip does not know about makes the result too large, least
// so at the low end of the band. 0 if a value is missing.
inline uint32_t ResonantInductance(uint32_t freqKHz, uint32_t capFemtoFarad)
{
    if (freqKHz == 0 || capFemtoFarad == 0)
        return 0;

    const double fourPiSquared = 39.47841760435743;
    double microHenry = 1e15 / (fourPiSquared * (double)freqKHz * (double)freqKHz * (double)capFemtoFarad);

    return (uint32_t)(microHenry + 0.5);
}

// A tuner preset: a frequency inside the band, or 0 for "not used".
inline bool ValidPresetFrequency(uint32_t freq, uint16_t minimum, uint16_t maximum)
{
    return freq == 0 || (freq >= minimum && freq <= maximum);
}

} // namespace RadioLogic

#endif
