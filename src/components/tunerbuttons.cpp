#include "tunerbuttons.hpp"

void TunerButtonsClass::Setup(TwoWire *twowire, uint8_t adr)
{
    _panel.Setup(twowire, adr);
}

Command TunerButtonsClass::Loop()
{
    uint8_t fired = _panel.Loop();

    _savePresetHeld = (_panel.Held() & SavePreset) != 0;

    if(fired & SeekStop) return Command::SeekStop;
    if(fired & SeekDown) return Command::SeekDown;
    if(fired & SeekUp) return Command::SeekUp;
    if(fired & BigStepUp) return Command::BigStepUp;
    if(fired & BigStepDown) return Command::BigStepDown;
    if(fired & StepDown) return Command::StepDown;
    if(fired & StepUp) return Command::StepUp;

    return Command::None;
}

TunerButtonsClass TunerButtons;
