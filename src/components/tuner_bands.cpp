#include "tuner_bands.hpp"

namespace
{
    // Channel filters, as an index of the chip
    constexpr uint8_t FmBandwidthAuto = 0;
    constexpr uint8_t AmBandwidth3kHz = 2;

    // The raster is the channel raster of the band: 9 kHz on LW and MW, 5 kHz
    // on SW. The AGC stays on (disableAgc 0), without it strong stations
    // overdrive the receiver.
    // The limits follow the data sheet of the Si4735-B20: LW 153-279 kHz,
    // MW 520-1710 kHz, SW 2.3-21.85 MHz. LW and MW start on the 9 kHz
    // raster (153 = 17 x 9, 522 = 58 x 9, 1710 = 190 x 9).
    const Band Bands[TunerBands::Count] = {
        // name, type,        min,   max, default, raster, steps, bandwidth, AGC off, index, AVC
        {"LW",  BandType::Lw,  153,   279,   153,  9,  1,  9, AmBandwidth3kHz, 0, 0, 32},
        {"MW",  BandType::Mw,  522,  1710,   783,  9,  1,  9, AmBandwidth3kHz, 0, 0, 32},
        {"SW1", BandType::Sw, 4000,  5500,  4885,  5,  1,  5, AmBandwidth3kHz, 0, 0, 32},
        {"SW2", BandType::Sw, 5500,  6500,  6000,  5,  1,  5, AmBandwidth3kHz, 0, 0, 32},
        {"SW3", BandType::Sw, 7200,  8000,  7200,  5,  1,  5, AmBandwidth3kHz, 0, 0, 40},
        {"UKW", BandType::Fm, 8790, 10800, 10390, 10, 10, 20, FmBandwidthAuto, 1, 0, 0},
        // LW, MW and SW in one (from 153 kHz to 21.85 MHz)
        {"ALL", BandType::Sw,  153, 21850, 15000,  5,  1,  5, AmBandwidth3kHz, 0, 0, 48},
    };
}

namespace TunerBands
{
    const Band &Get(uint8_t index)
    {
        return Bands[index];
    }

    int IndexOf(const String &name)
    {
        for(uint8_t i = 0; i < WithButton; i++)
        {
            if(name == Bands[i].name)
                return i;
        }

        return -1;
    }
}
