// Timers on top of millis(). All of them survive its overflow after 49 days.

#ifndef RADIO_LOGIC_TIMERS_HPP
#define RADIO_LOGIC_TIMERS_HPP

#include <stdint.h>

namespace RadioLogic
{

// Something that happens again and again, with more than a certain time in
// between.
class IntervalTimer
{
public:
    explicit IntervalTimer(uint32_t intervalMs) : _intervalMs(intervalMs) {}

    // True once the interval has passed. The next one starts right away.
    bool Due(uint32_t now)
    {
        if ((uint32_t)(now - _last) <= _intervalMs)
            return false;

        _last = now;
        return true;
    }

    // Starts the interval again
    void Restart(uint32_t now) { _last = now; }

private:
    uint32_t _intervalMs;
    uint32_t _last = 0;
};

// Something that happens once, some time after it was scheduled.
class OneShotTimer
{
public:
    void Schedule(uint32_t now, uint32_t delayMs)
    {
        _at = now + delayMs;
        _pending = true;
    }

    void Cancel() { _pending = false; }

    bool Pending() const { return _pending; }

    // True once, when the time has come
    bool Take(uint32_t now)
    {
        if (!_pending || (int32_t)(now - _at) < 0)
            return false;

        _pending = false;
        return true;
    }

private:
    uint32_t _at = 0;
    bool _pending = false;
};

} // namespace RadioLogic

#endif
