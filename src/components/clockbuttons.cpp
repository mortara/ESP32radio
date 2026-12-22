#include "clock_buttons.hpp"

ClockButtons::ClockButtons(TwoWire* twowire, uint8_t adr)
{
    _panel.Setup(twowire, adr);
}

void ClockButtons::DisplayInfo()
{
    if(!_panel.IsActive())
        return;

    uint8_t raw = _panel.ReadRaw();

    String line;
    for(uint8_t i = 0; i < 8; i++)
    {
        // The level at the pin: a pressed button pulls it down
        line += (raw & (1 << i)) ? "0 " : "1 ";
    }

    pmLogging.LogLn(line);
}

int ClockButtons::ReadButton()
{
    return RadioLogic::LowestBit(_panel.ReadRaw()) + 1;
}

int ClockButtons::Loop()
{
    int button = RadioLogic::LowestBit(_panel.Loop()) + 1;

    if(button != 0)
        pmLogging.LogLn("Clockbutton " + String(button) + " pressed!");

    return button;
}
