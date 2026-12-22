// The latching clock button that chooses debug mode.

#ifndef RADIO_LOGIC_MODE_SWITCH_HPP
#define RADIO_LOGIC_MODE_SWITCH_HPP

#include <stdint.h>

namespace RadioLogic
{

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
