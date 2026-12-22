// Push buttons read as a bit mask from a port expander.

#ifndef RADIO_LOGIC_BUTTONS_HPP
#define RADIO_LOGIC_BUTTONS_HPP

#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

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
        if (raw != _candidate)
        {
            _candidate = raw;
            _candidateSince = now;
        }

        uint8_t fired = 0;
        if (_candidate != _stable && (uint32_t)(now - _candidateSince) >= _debounceMs)
            fired = acceptCandidate(now);

        for (uint8_t i = 0; i < 8; i++)
        {
            if (!(_stable & (1 << i)))
                continue;

            if (repeatDue(i, now))
                fired |= (uint8_t)(1 << i);

            noteLongPress(i, now);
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
    // The raw state has been at rest long enough: it becomes the debounced
    // state. Returns the buttons that went down.
    uint8_t acceptCandidate(uint32_t now)
    {
        uint8_t changed = _candidate ^ _stable;
        uint8_t pressed = _candidate & changed;
        _stable = _candidate;
        _longFired &= (uint8_t)~changed;

        for (uint8_t i = 0; i < 8; i++)
        {
            if (pressed & (1 << i))
            {
                _pressedAt[i] = now;
                _nextRepeat[i] = now + _repeatDelayMs;
            }
        }

        return pressed;
    }

    // True when a held button of the repeat mask fires again
    bool repeatDue(uint8_t button, uint32_t now)
    {
        if (!(_repeatMask & (1 << button)) || (int32_t)(now - _nextRepeat[button]) < 0)
            return false;

        _nextRepeat[button] = now + _repeatMs;
        return true;
    }

    void noteLongPress(uint8_t button, uint32_t now)
    {
        uint8_t bit = (uint8_t)(1 << button);
        if ((_longFired & bit) || (uint32_t)(now - _pressedAt[button]) < _longPressMs)
            return;

        _longFired |= bit;
        _longPending |= bit;
    }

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

} // namespace RadioLogic

#endif
