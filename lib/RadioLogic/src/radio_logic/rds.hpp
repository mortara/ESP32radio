// RDS: clock time and station names.

#ifndef RADIO_LOGIC_RDS_HPP
#define RADIO_LOGIC_RDS_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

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

// One character of the RDS character set as UTF-8. German umlauts are
// translated, other characters outside ASCII and control characters become a
// blank. Returns the number of bytes (1 or 2).
inline size_t RdsCharToUtf8(unsigned char c, char out[2])
{
    struct Umlaut
    {
        unsigned char rds;
        unsigned char utf8;     // second byte, the first one is always 0xC3
    };

    static const Umlaut umlauts[] = {
        {0x91, 0xA4}, {0x97, 0xB6}, {0x99, 0xBC},   // ä ö ü
        {0xD1, 0x84}, {0xD7, 0x96}, {0xD9, 0x9C},   // Ä Ö Ü
        {0x8D, 0x9F},                               // ß
    };

    for (const Umlaut &umlaut : umlauts)
    {
        if (umlaut.rds == c)
        {
            out[0] = (char)0xC3;
            out[1] = (char)umlaut.utf8;
            return 2;
        }
    }

    out[0] = (c >= 0x20 && c < 0x7F) ? (char)c : ' ';
    return 1;
}

// Converts an RDS station name (8 characters of the RDS character set, maybe
// shorter) to UTF-8, see RdsCharToUtf8(). The result is trimmed.
// out needs room for 17 bytes. Returns the length of the result.
inline size_t RdsNameToUtf8(const char *name, size_t nameLength, char *out, size_t outSize)
{
    if (out == NULL || outSize == 0)
        return 0;

    size_t characters = 0;
    if (name != NULL)
        characters = strnlen(name, nameLength < 8 ? nameLength : 8);

    size_t pos = 0;

    for (size_t i = 0; i < characters; i++)
    {
        char text[2];
        size_t length = RdsCharToUtf8((unsigned char)name[i], text);

        // Leading blanks are skipped
        if (pos == 0 && text[0] == ' ')
            continue;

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

} // namespace RadioLogic

#endif
