// The channel relay board.

#ifndef RADIO_LOGIC_RELAYS_HPP
#define RADIO_LOGIC_RELAYS_HPP

#include <stdint.h>

namespace RadioLogic
{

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

} // namespace RadioLogic

#endif
