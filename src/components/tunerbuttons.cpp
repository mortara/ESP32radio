#include "tunerbuttons.hpp"

void TunerButtonsClass::Setup(TwoWire *twowire, uint8_t adr)
{
    _panel.Setup(twowire, adr);
}

Command TunerButtonsClass::Loop()
{
    uint8_t fired = _panel.Loop();

    SavePresetButtonPressed = (_panel.Held() & 0x01) != 0;

    if(fired & 0x10) return Command::SeekStop;
    if(fired & 0x08) return Command::SeekDown;
    if(fired & 0x20) return Command::SeekUp;
    if(fired & 0x40) return Command::BigStepUp;
    if(fired & 0x04) return Command::BigStepDown;
    if(fired & 0x02) return Command::StepDown;
    if(fired & 0x80) return Command::StepUp;

    return Command::None;
}

TunerButtonsClass TunerButtons;
