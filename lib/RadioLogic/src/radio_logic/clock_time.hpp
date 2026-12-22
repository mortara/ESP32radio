// Telling a real clock time from one that has never been set.

#ifndef RADIO_LOGIC_CLOCK_TIME_HPP
#define RADIO_LOGIC_CLOCK_TIME_HPP

#include <stdint.h>

namespace RadioLogic
{

// 2024-01-01 00:00:00 UTC. No clock of a running radio can be before that.
static const int64_t EarliestPlausibleTime = 1704067200;

// Is this unix time (UTC) from a clock that has been set?
inline bool PlausibleTime(int64_t utc)
{
    return utc > EarliestPlausibleTime;
}

} // namespace RadioLogic

#endif
