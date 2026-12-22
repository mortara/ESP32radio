#include "tuner_store.hpp"
#include "pmCommonLib.hpp"
#include <Preferences.h>

namespace
{
    const char *const KeyLastPreset = "LASTPRESET";
    const char *const KeyCatalog = "CATALOG";

    String presetKey(uint8_t index)
    {
        return "PRESET_" + String(index);
    }

    // Every band has a namespace of its own. The destructor of Preferences
    // closes it again.
    bool openBand(Preferences &prefs, const Band &band)
    {
        String name = "radio_tuner_" + String(band.name);
        if(prefs.begin(name.c_str(), false))
            return true;

        pmLogging.LogLn("Could not open preferences " + name);
        return false;
    }

    // Only changed values are written, to spare the flash
    void putIfChanged(Preferences &prefs, const char *key, uint16_t value)
    {
        if(!prefs.isKey(key) || prefs.getUShort(key, 0) != value)
            prefs.putUShort(key, value);
    }

    void putFrequencies(Preferences &prefs, const BandPresets &presets)
    {
        for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
            putIfChanged(prefs, presetKey(i).c_str(), presets.frequencies[i]);
    }
}

int BandPresets::IndexOf(uint16_t frequency) const
{
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        if(frequencies[i] == frequency)
            return i;
    }

    return -1;
}

namespace TunerStore
{
    BandPresets LoadPresets(const Band &band)
    {
        BandPresets presets;
        presets.frequencies[0] = band.defaultFrequency;

        Preferences prefs;
        if(!openBand(prefs, band))
            return presets;

        for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
            presets.frequencies[i] = prefs.getUShort(presetKey(i).c_str(), presets.frequencies[i]);

        uint16_t last = prefs.getUShort(KeyLastPreset, 0);
        presets.last = last < Config::PRESET_COUNT ? (uint8_t)last : 0;

        return presets;
    }

    bool SaveFrequencies(const Band &band, const BandPresets &presets)
    {
        Preferences prefs;
        if(!openBand(prefs, band))
            return false;

        putFrequencies(prefs, presets);
        return true;
    }

    bool SavePresets(const Band &band, const BandPresets &presets)
    {
        Preferences prefs;
        if(!openBand(prefs, band))
            return false;

        putFrequencies(prefs, presets);
        putIfChanged(prefs, KeyLastPreset, presets.last);
        return true;
    }

    BandCatalog LoadCatalog(const Band &band)
    {
        BandCatalog catalog;

        Preferences prefs;
        if(!openBand(prefs, band) || !prefs.isKey(KeyCatalog))
            return catalog;

        size_t size = prefs.getBytesLength(KeyCatalog);
        if(size > RadioLogic::CatalogHeaderSize + BandCatalog::MaxStations * RadioLogic::CatalogEntrySize)
            return catalog;

        std::vector<uint8_t> data(size);
        if(prefs.getBytes(KeyCatalog, data.data(), size) != size)
            return catalog;

        std::vector<RadioLogic::CatalogEntry> stations(BandCatalog::MaxStations);
        uint32_t time = 0;
        int count = RadioLogic::CatalogUnpack(data.data(), size, band.minimum, band.maximum, stations.data(), BandCatalog::MaxStations, time);
        if(count < 0)
            return catalog;

        stations.resize(count);
        catalog.stations = std::move(stations);
        catalog.time = time;
        return catalog;
    }

    bool SaveCatalog(const Band &band, const BandCatalog &catalog)
    {
        std::vector<uint8_t> data(RadioLogic::CatalogHeaderSize + catalog.stations.size() * RadioLogic::CatalogEntrySize);
        size_t size = RadioLogic::CatalogPack(catalog.stations.data(), (uint8_t)catalog.stations.size(), catalog.time, data.data(), data.size());

        Preferences prefs;
        bool ok = size > 0 && openBand(prefs, band) && prefs.putBytes(KeyCatalog, data.data(), size) == size;

        if(!ok)
            pmLogging.LogLn("Could not store the catalogue of " + String(band.name));

        return ok;
    }
}
