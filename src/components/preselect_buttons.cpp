#include "preselect_buttons.hpp"

PreselectButtons::PreselectButtons(TwoWire* twowire, uint8_t adr)
{
    _panel.Setup(twowire, adr);
}

int PreselectButtons::Loop()
{
    uint8_t fired = _panel.Loop();

    return RadioLogic::LowestBit(fired) + 1;
}
