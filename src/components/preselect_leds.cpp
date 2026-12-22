#include "preselect_leds.hpp"

PreselectLeds::PreselectLeds(TwoWire *twowire, uint8_t adr)
{
    _expander.BeginOutputs(twowire, adr, "preselect led strip", LOW);
}

void PreselectLeds::Show(uint8_t preset)
{
    _expander.Write(preset < 8 ? (uint8_t)(1 << preset) : 0);
}

void PreselectLeds::AllOff()
{
    _expander.Write(0);
}
