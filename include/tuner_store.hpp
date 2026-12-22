// What the tuner keeps in flash for every band: the station presets and the
// catalogue of the last band scan.

#ifndef TUNER_STORE_H
#define TUNER_STORE_H

#include <Arduino.h>
#include <vector>
#include <radio_logic.h>
#include "pins.h"
#include "tuner_bands.hpp"

struct BandPresets
{
    uint16_t frequencies[Config::PRESET_COUNT] = {0};   // in the unit of the band, 0 = not used
    uint8_t last = 0;                                   // the one used last

    // The preset with this frequency, -1 if there is none
    int IndexOf(uint16_t frequency) const;
};

struct BandCatalog
{
    static const uint8_t MaxStations = 60;

    std::vector<RadioLogic::CatalogEntry> stations;
    uint32_t time = 0;                                  // unix time of the scan, 0 = unknown
};

namespace TunerStore
{
    // A band that was never saved has its default frequency on the first preset
    BandPresets LoadPresets(const Band &band);

    bool SavePresets(const Band &band, const BandPresets &presets);
    // The same without touching the stored "last used preset"
    bool SaveFrequencies(const Band &band, const BandPresets &presets);

    // Empty if there is none
    BandCatalog LoadCatalog(const Band &band);
    bool SaveCatalog(const Band &band, const BandCatalog &catalog);
}

#endif
