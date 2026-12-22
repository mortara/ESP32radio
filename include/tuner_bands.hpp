// The bands of the tuner and how the chip is set up for them.

#ifndef TUNER_BANDS_H
#define TUNER_BANDS_H

#include <Arduino.h>

enum class BandType : uint8_t { Fm, Mw, Sw, Lw };

// Frequencies and steps are in the unit of the band: 10 kHz on FM, 1 kHz on AM
struct Band
{
    const char *name;
    BandType type;
    uint16_t minimum;
    uint16_t maximum;
    uint16_t defaultFrequency;      // until a preset has been stored

    uint8_t raster;                 // spacing of the channels
    uint8_t smallStep;              // steps of the tuner buttons
    uint8_t bigStep;

    uint8_t bandwidth;              // channel filter, as an index of the chip
    uint8_t disableAgc;
    uint8_t agcIndex;
    uint8_t avcMaxGain;             // AM only

    bool IsFm() const { return type == BandType::Fm; }

    // LW and MW are received with the ferrite rod, which the chip tunes with
    // its capacitor. SW comes from the wire antenna.
    bool UsesFerriteRod() const { return type == BandType::Mw || type == BandType::Lw; }

    bool Contains(int32_t frequency) const { return frequency >= minimum && frequency <= maximum; }
};

namespace TunerBands
{
    constexpr uint8_t Count = 7;

    // The bands with a button on the radio (everything but "ALL"), in the
    // order of the buttons LW .. FM
    constexpr uint8_t WithButton = 6;

    constexpr uint8_t Default = 5;      // UKW

    // The finest step of the chip on every band: 10 kHz on FM, 1 kHz on AM
    constexpr uint8_t FinestStep = 1;

    // index < Count
    const Band &Get(uint8_t index);

    // Index of a band with a button by its name ("LW" ... "UKW"), -1 if there is none
    int IndexOf(const String &name);
}

#endif
