#include "tuner_receiver.hpp"
#include "dacindicator.hpp"
#include "pins.h"
#include "pmCommonLib.hpp"
#include <radio_logic.h>

namespace
{
    // Arguments of the library that are plain numbers there
    constexpr uint8_t PowerUpInFmMode = 0;
    constexpr uint8_t DeEmphasis50us = 1;       // as used in Europe
}

bool TunerReceiver::Begin()
{
    pinMode(Pins::SI4735_RESET, OUTPUT);
    digitalWrite(Pins::SI4735_RESET, HIGH);

    if(_chip.getDeviceI2CAddress(Pins::SI4735_RESET) == 0)
    {
        pmLogging.LogLn("Si4735 not found!");
        return false;
    }

    _chip.setMaxDelayPowerUp(PowerUpDelayMs);
    _chip.setup(Pins::SI4735_RESET, 0, PowerUpInFmMode, SI473X_ANALOG_AUDIO, XOSCEN_CRYSTAL, 0);

    // setup() has read the firmware information. The part number is the last
    // two digits as a number (35), version and revision are ASCII.
    _chipInfo = "Si47" + String(_chip.getFirmwarePN())
              + " Firmware " + String((char)_chip.getFirmwareFWMAJOR()) + "." + String((char)_chip.getFirmwareFWMINOR())
              + " Rev. " + String((char)_chip.getFirmwareCHIPREV());
    pmLogging.LogLn(_chipInfo);

    PowerDown();
    _lastSignalUpdate = millis();
    return true;
}

void TunerReceiver::PowerDown()
{
    if(_chipOn)
        Mute(true);

    _chip.powerDown();
    _chip.ForgetMode();
    _chipOn = false;
}

// ---------------------------------------------------------------------------
// Band
// ---------------------------------------------------------------------------

void TunerReceiver::SelectBand(uint8_t index)
{
    const Band &band = TunerBands::Get(index);

    // Quiet while the chip changes mode and retunes. Changing between FM and
    // AM powers the chip down and up again, which also unmutes it.
    if(_chipOn)
        Mute(true);

    if(band.IsFm())
        setupFm(band);
    else
        setupAm(band);

    _chip.setVolume(_volume);
    _bandIndex = (int8_t)index;

    setDialRange(band);
}

void TunerReceiver::setupFm(const Band &band)
{
    pmLogging.LogLn("... FM Mode band " + String(band.name));

    _chip.setFM(band.minimum, band.maximum, band.defaultFrequency, band.raster);
    _chipOn = true;
    Mute(true);

    _chip.setFmBandwidth(band.bandwidth);
    _chip.setFmSoftMuteMaxAttenuation(0);
    _chip.setFmStereoOn();
    _chip.setFMDeEmphasis(DeEmphasis50us);
    // Groups with corrected bit errors are accepted, uncorrectable ones are not
    _chip.setRdsConfig(1, 2, 2, 2, 2);
    _chip.setFifoCount(1);

    _chip.setSeekFmLimits(band.minimum, band.maximum);
    _chip.setSeekFmSpacing(band.raster);
    _chip.setSeekFmRssiThreshold(FmSeekRssi);
    _chip.setSeekFmSNRThreshold(FmSeekSnr);
}

void TunerReceiver::setupAm(const Band &band)
{
    pmLogging.LogLn("... AM Mode band " + String(band.name));

    _chip.setAM(band.minimum, band.maximum, band.defaultFrequency, band.raster);
    _chipOn = true;
    Mute(true);

    // Tuning capacitor: automatic for the ferrite rod, fixed on SW. This has to
    // come after setAM(), which resets the value when it powers the chip up.
    _chip.setTuneFrequencyAntennaCapacitor(band.UsesFerriteRod() ? 0 : 1);

    _chip.setBandwidth(band.bandwidth, 1);
    _chip.setAmSoftMuteMaxAttenuation(0);
    _chip.setAutomaticGainControl(band.disableAgc, band.agcIndex);
    _chip.setAvcAmMaxGain(band.avcMaxGain);

    _chip.setSeekAmLimits(band.minimum, band.maximum);
    _chip.setSeekAmSpacing(band.raster);
}

// The frequency meter follows the scales printed on it. The short wave
// scales are not those of the bands here, there it runs over the whole band.
void TunerReceiver::setDialRange(const Band &band)
{
    switch(band.type)
    {
        case BandType::Fm:
            FrequencyIndicator.SetScale(Meters::FREQUENCY_FM_SCALE, sizeof(Meters::FREQUENCY_FM_SCALE) / sizeof(Meters::FREQUENCY_FM_SCALE[0]));
            break;
        case BandType::Mw:
            FrequencyIndicator.SetRange(DialMwMin, DialMwMax);
            break;
        case BandType::Lw:
            FrequencyIndicator.SetRange(DialLwMin, DialLwMax);
            break;
        default:
            FrequencyIndicator.SetRange(band.minimum, band.maximum);
            break;
    }
}

void TunerReceiver::ChangeVolume(bool louder)
{
    if(louder)
        _chip.volumeUp();
    else
        _chip.volumeDown();

    _volume = _chip.getVolume();
}

// ---------------------------------------------------------------------------
// Frequency
// ---------------------------------------------------------------------------

void TunerReceiver::noteFrequency(uint16_t frequency)
{
    _frequency = frequency;
    FrequencyIndicator.SetValue(frequency);
    _frequencyChangedAt = millis();
}

void TunerReceiver::Tune(int32_t frequency)
{
    if(!HasBand())
        return;

    const Band &band = CurrentBand();
    uint16_t wrapped = RadioLogic::WrapFrequency(frequency, band.minimum, band.maximum);

    _chip.setFrequency(wrapped);
    noteFrequency(wrapped);
}

void TunerReceiver::TuneQuietly(int32_t frequency)
{
    Tune(frequency);
    AcceptFrequency();
}

bool TunerReceiver::FrequencySettled(unsigned long now)
{
    if(_settledFrequency == _frequency || now - _frequencyChangedAt <= SettleMs)
        return false;

    _settledFrequency = _frequency;
    return true;
}

// ---------------------------------------------------------------------------
// Search of the chip
// ---------------------------------------------------------------------------

void TunerReceiver::StartSearch(bool up)
{
    const Band &band = CurrentBand();

    // The chip steps in units of the channel raster, so start on it
    uint16_t start = RadioLogic::SnapToRaster(_frequency, band.raster, band.minimum, band.maximum);
    if(start != _frequency)
        Tune(start);

    // Clear the "tune complete" flag of the last tune, the end of the search sets it again
    _chip.getStatus(1, 0);
    _chip.seekStation(up ? 1 : 0, 1);
}

TunerReceiver::Search TunerReceiver::PollSearch()
{
    _chip.getStatus(0, 0);

    uint16_t frequency = _chip.StatusFrequency();
    if(frequency != _frequency)
        noteFrequency(frequency);

    if(!_chip.getTuneCompleteTriggered())
        return Search::Running;

    // Not valid: the chip went through the whole band without finding anything
    bool found = _chip.getStatusValid();

    // Acknowledge the end of the search
    _chip.getStatus(1, 0);

    return found ? Search::Found : Search::NothingFound;
}

void TunerReceiver::CancelSearch()
{
    _chip.getStatus(1, 1);
    noteFrequency(_chip.StatusFrequency());
}

// ---------------------------------------------------------------------------
// Signal
// ---------------------------------------------------------------------------

void TunerReceiver::MeasureSignal(unsigned long now)
{
    readSignal();
    updateMeters();
    _lastSignalUpdate = now;
}

void TunerReceiver::RefreshSignal(unsigned long now)
{
    if(now - _lastSignalUpdate > SignalPollMs)
        MeasureSignal(now);
}

void TunerReceiver::ClearSignal()
{
    _signal = Signal();
    updateMeters();
}

void TunerReceiver::readSignal()
{
    _chip.getCurrentReceivedSignalQuality();

    Signal signal;
    signal.rssi = _chip.getCurrentRSSI();
    signal.snr = _chip.getCurrentSNR();

    if(HasBand() && CurrentBand().IsFm())
    {
        signal.stereo = _chip.getCurrentPilot();
        signal.blend = _chip.getCurrentStereoBlend();
        signal.multipath = _chip.getCurrentMultipath();
        signal.offset = (int8_t)_chip.getCurrentSignedFrequencyOffset();
    }
    else
    {
        // The tune status holds the tuning capacitor the chip has chosen
        _chip.getStatus(0, 0);
        signal.antennaCap = _chip.getAntennaTuningCapacitor();
    }

    _signal = signal;
}

// Signal meter: field strength. Tuning meter: where the dial is relative to
// the station, in the middle when it is tuned exactly.
void TunerReceiver::updateMeters()
{
    SignalIndicator.SetValue(_signal.rssi);

    // The chip reports the offset of the station from the tuned frequency:
    // tuned too low gives a positive offset, the needle goes to "-".
    // (It is 0 on AM, where the chip does not measure it.)
    TuningIndicator.SetValue(_signal.rssi >= TuningMeterMinRssi ? -_signal.offset : 0);
}

bool TunerReceiver::HasStation() const
{
    if(CurrentBand().IsFm())
        return _signal.rssi >= FmSeekRssi && _signal.snr >= FmSeekSnr;

    return _signal.rssi >= AmSeekRssi && _signal.snr >= AmSeekSnr;
}

bool TunerReceiver::StationCentred() const
{
    return abs(_signal.offset) <= FmSeekMaxOffset;
}
