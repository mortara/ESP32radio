// Designs of the web pages.

#ifndef RADIO_LOGIC_THEME_HPP
#define RADIO_LOGIC_THEME_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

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

} // namespace RadioLogic

#endif
