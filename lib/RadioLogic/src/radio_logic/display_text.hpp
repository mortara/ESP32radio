// Text for the character and LED matrix displays.

#ifndef RADIO_LOGIC_DISPLAY_TEXT_HPP
#define RADIO_LOGIC_DISPLAY_TEXT_HPP

#include <stddef.h>
#include <stdint.h>

namespace RadioLogic
{

// Marquee step interval: longer texts scroll faster, but never faster than
// minimumMs.
inline uint32_t MarqueeInterval(uint32_t baseMs, size_t textLength, uint32_t minimumMs = 50)
{
    uint32_t reduction = (uint32_t)textLength * 10U;

    if (baseMs <= minimumMs || reduction >= baseMs - minimumMs)
        return minimumMs;

    return baseMs - reduction;
}

// Reads one character of UTF-8 text and moves p behind it. Returns false for
// a damaged sequence, which is skipped. p must not be at the end of the text.
inline bool DecodeUtf8(const unsigned char *&p, uint32_t &codepoint)
{
    unsigned char first = *p++;

    if (first < 0x80)
    {
        codepoint = first;
        return true;
    }

    // Number of continuation bytes of this sequence
    int extra = 0;
    if ((first & 0xE0) == 0xC0)
        extra = 1;
    else if ((first & 0xF0) == 0xE0)
        extra = 2;
    else if ((first & 0xF8) == 0xF0)
        extra = 3;
    else
        return false; // stray continuation byte

    codepoint = first & (0x3F >> extra);
    for (int i = 0; i < extra; i++)
    {
        if ((*p & 0xC0) != 0x80)
            return false;

        codepoint = (codepoint << 6) | (*p++ & 0x3F);
    }

    // ASCII in more bytes than needed is not valid: U+FFFD, "unknown character"
    if (codepoint < 0x80)
        codepoint = 0xFFFD;

    return true;
}

// Characters that become more than one letter on the displays, or typographic
// ones with a plain counterpart. NULL if there is no entry.
inline const char *AsciiReplacement(uint32_t codepoint)
{
    struct Replacement
    {
        uint16_t codepoint;
        const char *text;
    };

    static const Replacement table[] = {
        {0xC4, "Ae"}, {0xD6, "Oe"}, {0xDC, "Ue"},                      // umlauts
        {0xE4, "ae"}, {0xF6, "oe"}, {0xFC, "ue"}, {0xDF, "ss"},
        {0x2018, "'"}, {0x2019, "'"},                                  // quotation marks
        {0x201C, "\""}, {0x201D, "\""}, {0x201E, "\""},
        {0x2013, "-"}, {0x2014, "-"},                                  // dashes
    };

    for (const Replacement &entry : table)
    {
        if (entry.codepoint == codepoint)
            return entry.text;
    }

    return NULL;
}

// The single ASCII character that comes closest, '?' if there is none
inline char ClosestAscii(uint32_t codepoint)
{
    // U+00C0 .. U+00FF without their accents
    static const char latin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";

    if (codepoint < 0x20 || codepoint == 0xA0)
        return ' ';
    if (codepoint < 0x80)
        return (char)codepoint;
    if (codepoint >= 0xC0 && codepoint <= 0xFF)
        return latin1[codepoint - 0xC0];

    return '?';
}

// Converts UTF-8 text to plain ASCII for the character displays, which cannot
// show UTF-8. German umlauts are written out (ae, oe, ue, ss), other Latin-1
// letters lose their accent, everything else becomes '?'.
// Returns the length of the result.
inline size_t ToDisplayAscii(const char *utf8, char *out, size_t outSize)
{
    if (out == NULL || outSize == 0)
        return 0;

    size_t pos = 0;
    const unsigned char *p = (const unsigned char *)(utf8 != NULL ? utf8 : "");

    while (*p != 0 && pos + 1 < outSize)
    {
        uint32_t codepoint = 0;
        if (!DecodeUtf8(p, codepoint))
            continue;

        const char *replacement = AsciiReplacement(codepoint);
        if (replacement == NULL)
        {
            out[pos++] = ClosestAscii(codepoint);
            continue;
        }

        while (*replacement != '\0' && pos + 1 < outSize)
            out[pos++] = *replacement++;
    }

    out[pos] = '\0';
    return pos;
}

} // namespace RadioLogic

#endif
