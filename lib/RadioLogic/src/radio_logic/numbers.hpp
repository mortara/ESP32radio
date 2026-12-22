// Small helpers for indices and limits.

#ifndef RADIO_LOGIC_NUMBERS_HPP
#define RADIO_LOGIC_NUMBERS_HPP

#include <stdint.h>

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

} // namespace RadioLogic

#endif
