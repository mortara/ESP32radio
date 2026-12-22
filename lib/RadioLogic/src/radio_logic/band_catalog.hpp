// Band catalogue: the stations a band scan has found, and how it is stored.

#ifndef RADIO_LOGIC_BAND_CATALOG_HPP
#define RADIO_LOGIC_BAND_CATALOG_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

struct CatalogEntry
{
    uint16_t freq;  // in the unit of the band (FM: 10 kHz, AM: kHz)
    uint8_t rssi;   // dBuV
    uint8_t snr;    // dB
    char name[8];   // RDS station name as received, padded with 0 or blanks
};

static const size_t CatalogHeaderSize = 6;
static const size_t CatalogEntrySize = 12;
static const uint8_t CatalogFormat = 1;

// Writes a catalogue in its storage format (little endian, independent of the
// compiler's struct layout). Returns the number of bytes, 0 if out is too small.
inline size_t CatalogPack(const CatalogEntry *entries, uint8_t count, uint32_t time, uint8_t *out, size_t outSize)
{
    size_t needed = CatalogHeaderSize + (size_t)count * CatalogEntrySize;
    if (out == NULL || outSize < needed || (count > 0 && entries == NULL))
        return 0;

    out[0] = CatalogFormat;
    out[1] = count;
    out[2] = (uint8_t)(time & 0xFF);
    out[3] = (uint8_t)((time >> 8) & 0xFF);
    out[4] = (uint8_t)((time >> 16) & 0xFF);
    out[5] = (uint8_t)((time >> 24) & 0xFF);

    uint8_t *p = out + CatalogHeaderSize;
    for (uint8_t i = 0; i < count; i++, p += CatalogEntrySize)
    {
        p[0] = (uint8_t)(entries[i].freq & 0xFF);
        p[1] = (uint8_t)(entries[i].freq >> 8);
        p[2] = entries[i].rssi;
        p[3] = entries[i].snr;
        memcpy(p + 4, entries[i].name, 8);
    }

    return needed;
}

// Reads a stored catalogue. Entries outside [minimum, maximum] are dropped,
// as are entries beyond maxCount. Returns the number of entries, -1 if the
// data is not a catalogue.
inline int CatalogUnpack(const uint8_t *in, size_t size, uint16_t minimum, uint16_t maximum, CatalogEntry *out,
                         uint8_t maxCount, uint32_t &time)
{
    time = 0;

    if (in == NULL || size < CatalogHeaderSize || in[0] != CatalogFormat)
        return -1;

    uint8_t count = in[1];
    if (size != CatalogHeaderSize + (size_t)count * CatalogEntrySize)
        return -1;

    time = (uint32_t)in[2] | ((uint32_t)in[3] << 8) | ((uint32_t)in[4] << 16) | ((uint32_t)in[5] << 24);

    int kept = 0;
    const uint8_t *p = in + CatalogHeaderSize;
    for (uint8_t i = 0; i < count && kept < maxCount; i++, p += CatalogEntrySize)
    {
        uint16_t freq = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
        if (freq < minimum || freq > maximum || out == NULL)
            continue;

        out[kept].freq = freq;
        out[kept].rssi = p[2];
        out[kept].snr = p[3];
        memcpy(out[kept].name, p + 4, 8);
        kept++;
    }

    return kept;
}

} // namespace RadioLogic

#endif
