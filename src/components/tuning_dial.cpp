#include "tuning_dial.hpp"
#include "rotary_encoder.hpp"
#include <radio_logic.h>

void TuningDial::Reset()
{
    _lastCount = RotaryEncoder.GetCounter();
    RotaryEncoder.TakeSwitchPress();
}

void TuningDial::SelectBand(const Band &band)
{
    _coarseStep = band.raster;
    _fine = !band.IsFm();
}

void TuningDial::PollButton()
{
    if(!RotaryEncoder.TakeSwitchPress())
        return;

    _fine = !_fine;
    pmLogging.LogLn(String("Dial tunes ") + (_fine ? "fine" : "coarse") + ", step " + String(step()));
}

int32_t TuningDial::TakeSteps(unsigned long now)
{
    if(now - _lastRead <= PollIntervalMs)
        return 0;
    _lastRead = now;

    int64_t count = RotaryEncoder.GetCounter();
    int32_t clicks = (int32_t)(count - _lastCount);
    _lastCount = count;

    return RadioLogic::DialSteps(clicks);
}

int32_t TuningDial::Target(uint16_t frequency, int32_t steps) const
{
    return RadioLogic::StepOnRaster(frequency, step(), steps);
}
