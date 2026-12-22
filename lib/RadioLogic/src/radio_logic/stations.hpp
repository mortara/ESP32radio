// Checks for internet radio stations entered on the web page.

#ifndef RADIO_LOGIC_STATIONS_HPP
#define RADIO_LOGIC_STATIONS_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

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

} // namespace RadioLogic

#endif
