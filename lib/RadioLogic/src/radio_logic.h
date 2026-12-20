// Hardware independent logic of the radio.
//
// Everything in here is plain C++ without any Arduino dependency, so it can be
// unit tested on the host:  pio test -e native

#ifndef RADIO_LOGIC_H
#define RADIO_LOGIC_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

// Wraps an index into [0, count). Works for negative values, so "previous"
// from the first entry lands on the last one.
inline int WrapIndex(int index, int count)
{
    if (count <= 0)
        return 0;

    return ((index % count) + count) % count;
}

inline int ClampInt(int value, int low, int high)
{
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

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

// Decodes the clock time of an RDS group 4A (blocks B, C and D) to UTC unix
// time. Returns false for other groups and for implausible values.
inline bool RdsClockTimeToUtc(uint16_t blockB, uint16_t blockC, uint16_t blockD, int64_t &utc)
{
    // Group type 4, version A
    if ((blockB >> 11) != 0x08)
        return false;

    uint32_t mjd = ((uint32_t)(blockB & 0x03) << 15) | (uint32_t)(blockC >> 1);
    uint32_t hour = ((uint32_t)(blockC & 0x01) << 4) | (uint32_t)(blockD >> 12);
    uint32_t minute = (blockD >> 6) & 0x3F;

    // Modified Julian Date 40587 is 1970-01-01
    if (mjd < 40587 || hour > 23 || minute > 59)
        return false;

    utc = (int64_t)(mjd - 40587) * 86400 + (int64_t)hour * 3600 + (int64_t)minute * 60;
    return true;
}

// Marquee step interval: longer texts scroll faster, but never faster than
// minimumMs.
inline uint32_t MarqueeInterval(uint32_t baseMs, size_t textLength, uint32_t minimumMs = 50)
{
    uint32_t reduction = (uint32_t)textLength * 10U;

    if (baseMs <= minimumMs || reduction >= baseMs - minimumMs)
        return minimumMs;

    return baseMs - reduction;
}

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

// Debouncing and edge detection for up to 8 buttons read as one bit mask.
//
// Update() is fed the raw state (bit set = button down) and returns the bits
// that "fire" right now: once when a button goes down and, for buttons in the
// repeat mask, again and again while it is held.
class ButtonBank
{
public:
    explicit ButtonBank(uint32_t debounceMs = 40, uint8_t repeatMask = 0, uint32_t repeatDelayMs = 600,
                        uint32_t repeatMs = 200, uint32_t longPressMs = 1500)
        : _debounceMs(debounceMs), _repeatDelayMs(repeatDelayMs), _repeatMs(repeatMs), _longPressMs(longPressMs),
          _repeatMask(repeatMask)
    {
        memset(_pressedAt, 0, sizeof(_pressedAt));
        memset(_nextRepeat, 0, sizeof(_nextRepeat));
    }

    uint8_t Update(uint8_t raw, uint32_t now)
    {
        uint8_t fired = 0;

        if (raw != _candidate)
        {
            _candidate = raw;
            _candidateSince = now;
        }

        if (_candidate != _stable && (uint32_t)(now - _candidateSince) >= _debounceMs)
        {
            uint8_t pressed = _candidate & (uint8_t)~_stable;
            uint8_t released = _stable & (uint8_t)~_candidate;
            _stable = _candidate;

            for (uint8_t i = 0; i < 8; i++)
            {
                if (pressed & (1 << i))
                {
                    _pressedAt[i] = now;
                    _nextRepeat[i] = now + _repeatDelayMs;
                }
            }

            _longFired &= (uint8_t)~(pressed | released);
            fired |= pressed;
        }

        for (uint8_t i = 0; i < 8; i++)
        {
            uint8_t bit = (uint8_t)(1 << i);
            if (!(_stable & bit))
                continue;

            if ((_repeatMask & bit) && (int32_t)(now - _nextRepeat[i]) >= 0)
            {
                fired |= bit;
                _nextRepeat[i] = now + _repeatMs;
            }

            if (!(_longFired & bit) && (uint32_t)(now - _pressedAt[i]) >= _longPressMs)
            {
                _longFired |= bit;
                _longPending |= bit;
            }
        }

        return fired;
    }

    // Debounced state: bit set = button is held down.
    uint8_t Held() const { return _stable; }

    // Buttons that have been held longer than longPressMs since the last call.
    // Each press is reported once.
    uint8_t TakeLongPressed()
    {
        uint8_t result = _longPending;
        _longPending = 0;
        return result;
    }

private:
    uint32_t _debounceMs;
    uint32_t _repeatDelayMs;
    uint32_t _repeatMs;
    uint32_t _longPressMs;
    uint8_t _repeatMask;

    uint8_t _candidate = 0;
    uint32_t _candidateSince = 0;
    uint8_t _stable = 0;
    uint8_t _longFired = 0;
    uint8_t _longPending = 0;
    uint32_t _pressedAt[8];
    uint32_t _nextRepeat[8];
};

// Index (0..7) of the lowest set bit, -1 if no bit is set.
inline int LowestBit(uint8_t mask)
{
    for (int i = 0; i < 8; i++)
    {
        if (mask & (1 << i))
            return i;
    }
    return -1;
}

// Which relays of the channel relay board are on: bit n stands for output Pn.
// Each sound channel uses two relays (left and right): channel 1 = P0/P1,
// 2 = P2/P3, 3 = P4/P5. P6 connects the wire antenna to the AM input of the
// tuner, independent of the sound channel. P7 is not used.
inline uint8_t RelayOutputs(uint8_t channel, bool antenna)
{
    uint8_t outputs = 0;

    if (channel >= 1 && channel <= 3)
        outputs = 0x03 << ((channel - 1) * 2);

    if (antenna)
        outputs |= 0x40;

    return outputs;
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

// Extracts the value of StreamTitle='...'; from an ICY metadata block.
// Returns false if the block has no title.
inline bool ParseStreamTitle(const char *meta, char *out, size_t outSize)
{
    if (meta == NULL || out == NULL || outSize == 0)
        return false;

    out[0] = '\0';

    const char *key = "StreamTitle='";
    const char *start = strstr(meta, key);
    if (start == NULL)
        return false;

    start += strlen(key);

    // The title itself may contain apostrophes, the value ends with ';
    const char *end = strstr(start, "';");
    if (end == NULL)
        end = strrchr(start, '\'');
    if (end == NULL)
        end = start + strlen(start);

    size_t len = (size_t)(end - start);
    if (len >= outSize)
        len = outSize - 1;

    memcpy(out, start, len);
    out[len] = '\0';
    return true;
}

// Splits a SHOUTcast/Icecast stream with interleaved metadata ("icy-metaint")
// into audio data and the current stream title.
class IcyParser
{
public:
    static const size_t MetaBufferSize = 512;
    static const size_t TitleSize = 128;

    IcyParser() { Reset(0); }

    // metaInt: number of audio bytes between two metadata blocks,
    // 0 or negative if the stream carries no metadata.
    void Reset(int metaInt)
    {
        _metaInt = metaInt > 0 ? (uint32_t)metaInt : 0;
        _audioLeft = _metaInt;
        _metaLeft = 0;
        _metaPos = 0;
        _state = StateAudio;
        _title[0] = '\0';
        _titleChanged = false;
    }

    // Consumes n input bytes and writes the contained audio bytes to out.
    // out needs room for n bytes and may be the same buffer as in.
    // Returns the number of audio bytes written.
    size_t Feed(const uint8_t *in, size_t n, uint8_t *out)
    {
        if (_metaInt == 0)
        {
            if (out != in)
                memmove(out, in, n);
            return n;
        }

        size_t written = 0;

        for (size_t i = 0; i < n; i++)
        {
            uint8_t b = in[i];

            switch (_state)
            {
            case StateAudio:
                out[written++] = b;
                if (--_audioLeft == 0)
                    _state = StateLength;
                break;

            case StateLength:
                _metaLeft = (uint32_t)b * 16U;
                _metaPos = 0;
                if (_metaLeft == 0)
                {
                    _audioLeft = _metaInt;
                    _state = StateAudio;
                }
                else
                {
                    _state = StateMeta;
                }
                break;

            case StateMeta:
                if (_metaPos < MetaBufferSize - 1)
                    _meta[_metaPos++] = (char)b;

                if (--_metaLeft == 0)
                {
                    _meta[_metaPos] = '\0';
                    finishMetaBlock();
                    _audioLeft = _metaInt;
                    _state = StateAudio;
                }
                break;
            }
        }

        return written;
    }

    const char *Title() const { return _title; }

    // True once after the title changed.
    bool TakeTitleChanged()
    {
        bool changed = _titleChanged;
        _titleChanged = false;
        return changed;
    }

private:
    enum State
    {
        StateAudio,
        StateLength,
        StateMeta
    };

    void finishMetaBlock()
    {
        char title[TitleSize];
        if (!ParseStreamTitle(_meta, title, sizeof(title)))
            return;

        if (strcmp(title, _title) != 0)
        {
            memcpy(_title, title, sizeof(_title));
            _titleChanged = true;
        }
    }

    uint32_t _metaInt;
    uint32_t _audioLeft;
    uint32_t _metaLeft;
    size_t _metaPos;
    State _state;
    char _meta[MetaBufferSize];
    char _title[TitleSize];
    bool _titleChanged;
};

// Converts UTF-8 text to plain ASCII for the character displays, which cannot
// show UTF-8. German umlauts are written out (ae, oe, ue, ss), other Latin-1
// letters lose their accent, everything else becomes '?'.
// Returns the length of the result.
inline size_t ToDisplayAscii(const char *utf8, char *out, size_t outSize)
{
    if (out == NULL || outSize == 0)
        return 0;

    static const char latin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";

    size_t pos = 0;

    if (utf8 != NULL)
    {
        const unsigned char *p = (const unsigned char *)utf8;

        while (*p != 0 && pos + 1 < outSize)
        {
            unsigned char c = *p++;

            if (c < 0x80)
            {
                out[pos++] = (c < 0x20) ? ' ' : (char)c;
                continue;
            }

            // Number of continuation bytes of this UTF-8 sequence
            int extra = 0;
            if ((c & 0xE0) == 0xC0)
                extra = 1;
            else if ((c & 0xF0) == 0xE0)
                extra = 2;
            else if ((c & 0xF8) == 0xF0)
                extra = 3;
            else
                continue; // stray continuation byte

            uint32_t codepoint = c & (0x3F >> extra);
            bool valid = true;
            for (int i = 0; i < extra; i++)
            {
                if ((*p & 0xC0) != 0x80)
                {
                    valid = false;
                    break;
                }
                codepoint = (codepoint << 6) | (*p++ & 0x3F);
            }

            if (!valid)
                continue;

            const char *replacement = NULL;
            char single[2] = {'?', '\0'};

            switch (codepoint)
            {
            case 0xC4: replacement = "Ae"; break;
            case 0xD6: replacement = "Oe"; break;
            case 0xDC: replacement = "Ue"; break;
            case 0xE4: replacement = "ae"; break;
            case 0xF6: replacement = "oe"; break;
            case 0xFC: replacement = "ue"; break;
            case 0xDF: replacement = "ss"; break;
            case 0x2018:
            case 0x2019: replacement = "'"; break;
            case 0x201C:
            case 0x201D:
            case 0x201E: replacement = "\""; break;
            case 0x2013:
            case 0x2014: replacement = "-"; break;
            default:
                if (codepoint >= 0xC0 && codepoint <= 0xFF)
                    single[0] = latin1[codepoint - 0xC0];
                else if (codepoint == 0xA0)
                    single[0] = ' ';
                replacement = single;
                break;
            }

            while (*replacement != '\0' && pos + 1 < outSize)
                out[pos++] = *replacement++;
        }
    }

    out[pos] = '\0';
    return pos;
}

// ---- Station presets, as edited on the web page ----------------------------

// A station name: 1 to 40 characters (not bytes, so umlauts count once), no
// control characters and not blank.
inline bool ValidStationName(const char *name)
{
    if (name == NULL)
        return false;

    size_t characters = 0;
    bool visible = false;

    for (const unsigned char *p = (const unsigned char *)name; *p != 0; p++)
    {
        if (*p < 0x20 || *p == 0x7F)
            return false;

        if (*p != ' ')
            visible = true;

        // Continuation bytes of a UTF-8 sequence do not start a character
        if ((*p & 0xC0) != 0x80)
            characters++;
    }

    return visible && characters <= 40;
}

// A stream address: http:// or https:// followed by something, at most 250
// bytes, without blanks or control characters (which could smuggle extra
// lines into the HTTP request).
inline bool ValidStreamUrl(const char *url)
{
    if (url == NULL)
        return false;

    size_t prefix = 0;
    if (strncmp(url, "http://", 7) == 0)
        prefix = 7;
    else if (strncmp(url, "https://", 8) == 0)
        prefix = 8;
    else
        return false;

    size_t length = strlen(url);
    if (length <= prefix || length > 250)
        return false;

    for (const unsigned char *p = (const unsigned char *)url; *p != 0; p++)
    {
        if (*p <= 0x20 || *p == 0x7F)
            return false;
    }

    return true;
}

// A tuner preset: a frequency inside the band, or 0 for "not used".
inline bool ValidPresetFrequency(uint32_t freq, uint16_t minimum, uint16_t maximum)
{
    return freq == 0 || (freq >= minimum && freq <= maximum);
}

// ---- Design of the web pages ----------------------------------------------

static const int ThemeCount = 3;

// The name the web pages use for a design, NULL for an unknown number
inline const char *ThemeName(int index)
{
    static const char *const names[ThemeCount] = {"classic", "modern", "rs555"};
    return (index >= 0 && index < ThemeCount) ? names[index] : NULL;
}

// The number a design is stored as, -1 for an unknown name
inline int ThemeIndex(const char *name)
{
    if (name == NULL)
        return -1;

    for (int i = 0; i < ThemeCount; i++)
    {
        if (strcmp(name, ThemeName(i)) == 0)
            return i;
    }

    return -1;
}

// ---- Band catalogue: the stations a band scan has found --------------------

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

// Converts an RDS station name (8 characters of the RDS character set, maybe
// shorter) to UTF-8. German umlauts are translated, other characters outside
// ASCII and control characters become blanks. The result is trimmed.
// out needs room for 17 bytes. Returns the length of the result.
inline size_t RdsNameToUtf8(const char *name, size_t nameLength, char *out, size_t outSize)
{
    if (out == NULL || outSize == 0)
        return 0;

    size_t pos = 0;

    for (size_t i = 0; name != NULL && i < nameLength && i < 8 && name[i] != '\0'; i++)
    {
        unsigned char c = (unsigned char)name[i];
        const char *text = " ";
        char single[2] = {' ', '\0'};

        switch (c)
        {
        case 0x91: text = "\xC3\xA4"; break; // ä
        case 0x97: text = "\xC3\xB6"; break; // ö
        case 0x99: text = "\xC3\xBC"; break; // ü
        case 0xD1: text = "\xC3\x84"; break; // Ä
        case 0xD7: text = "\xC3\x96"; break; // Ö
        case 0xD9: text = "\xC3\x9C"; break; // Ü
        case 0x8D: text = "\xC3\x9F"; break; // ß
        default:
            if (c >= 0x20 && c < 0x7F)
            {
                single[0] = (char)c;
                text = single;
            }
            break;
        }

        // Leading blanks are skipped
        if (pos == 0 && text[0] == ' ')
            continue;

        size_t length = strlen(text);
        if (pos + length + 1 > outSize)
            break;

        memcpy(out + pos, text, length);
        pos += length;
    }

    while (pos > 0 && out[pos - 1] == ' ')
        pos--;

    out[pos] = '\0';
    return pos;
}

    // --- Debug switch ----------------------------------------------------------

    // Clock button 7 latches and chooses debug mode. portByte is what the
    // expander of the clock buttons returns (0 = pressed, button 7 is bit 6).
    // A read that failed is never "pressed", and button 8 (rescue mode, bit 7)
    // wins: it is the mode that touches the least hardware.
    inline bool DebugSwitchOn(bool readOk, uint8_t portByte)
    {
        if(!readOk)
            return false;

        bool debug = (portByte & 0x40) == 0;
        bool rescue = (portByte & 0x80) == 0;

        return debug && !rescue;
    }

    // Watches a latching switch that chooses the mode the device starts in.
    // Update() returns true once the switch has shown the other position than
    // at start for holdMs without a break: time to restart. Failed reads do
    // not count and break a run.
    class ModeSwitch
    {
        public:
            ModeSwitch(bool startedOn, uint32_t holdMs) : _startedOn(startedOn), _holdMs(holdMs) {}

            bool Update(bool readOk, bool on, uint32_t now)
            {
                if(!readOk || on == _startedOn)
                {
                    _differs = false;
                    return false;
                }

                if(!_differs)
                {
                    _differs = true;
                    _since = now;
                }

                return (uint32_t)(now - _since) >= _holdMs;
            }

        private:
            bool _startedOn;
            uint32_t _holdMs;
            bool _differs = false;
            uint32_t _since = 0;
    };

} // namespace RadioLogic

#endif
