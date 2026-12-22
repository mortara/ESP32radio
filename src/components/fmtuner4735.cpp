#include "fmtuner4735.hpp"
#include "dacindicator.hpp"
#include "menu.hpp"
#include "tunerbuttons.hpp"
#include <radio_logic.h>

FMTuner4735::FMTuner4735()
{
    pmLogging.LogLn("Start Si4735 ...");

    // The chip stays off until the tuner becomes the audio source
    _active = _receiver.Begin();
    if(!_active)
        return;

    _dial.Reset();
    _rds.Restart(millis());
    _displayPageSince = millis();
}

// ---------------------------------------------------------------------------
// Start, stop, band
// ---------------------------------------------------------------------------

uint8_t FMTuner4735::Start()
{
    if(!_active)
        return 0;

    pmLogging.LogLn("FMTuner start ...");

    SignalIndicator.SetRange(0, TunerReceiver::SignalMeterMax);
    TuningIndicator.SetRange(-TunerReceiver::TuningMeterMaxOffset, TunerReceiver::TuningMeterMaxOffset);

    // Stop() powers the chip down, which loses all settings: apply the band again
    _running = true;
    applyBand(_requestedBand);

    _dial.Reset();

    DisplayInfo();

    return _presets.last;
}

void FMTuner4735::Stop()
{
    if(!_active || !_running)
        return;

    pmLogging.LogLn("FMTuner stop ...");

    stopSeek();
    savePresets();

    _receiver.PowerDown();
    _receiver.ClearSignal();
    _running = false;
}

void FMTuner4735::SelectBand(uint8_t band)
{
    if(band >= TunerBands::Count)
    {
        pmLogging.LogLn("Invalid band " + String(band));
        return;
    }

    _requestedBand = band;

    if(_running && band != _receiver.BandIndex())
        applyBand(band);
}

// Configures the chip for a band and tunes to the last used preset of it
void FMTuner4735::applyBand(uint8_t bandIndex)
{
    stopSeek();
    pmLogging.LogLn("Switch to band " + String(bandIndex));

    // Keep the presets of the band we are leaving
    if(_receiver.BandIndex() != bandIndex)
        savePresets();

    _receiver.SelectBand(bandIndex);

    const Band &band = _receiver.CurrentBand();
    _dial.SelectBand(band);

    pmLogging.LogLn("Load presets for band " + String(bandIndex));
    _presets = TunerStore::LoadPresets(band);
    SwitchPreset(_presets.last);

    // Tuning to the preset is not a manual frequency change
    _receiver.AcceptFrequency();

    _rds.Clear();
    _receiver.Mute(false);

    sendMQTTState();
}

// ---------------------------------------------------------------------------
// Tuning
// ---------------------------------------------------------------------------

void FMTuner4735::TuneTo(uint16_t frequency)
{
    if(!playing() || !_receiver.CurrentBand().Contains(frequency))
        return;

    stopSeek();
    _receiver.Tune(frequency);
}

void FMTuner4735::step(int32_t delta)
{
    stopSeek();
    _receiver.Tune((int32_t)_receiver.Frequency() + delta);

    pmLogging.LogLn((delta > 0 ? "Frequency up " : "Frequency down ") + String(abs(delta)));
}

void FMTuner4735::startSeek(bool up)
{
    stopSeek();
    _seeker.Start(up, millis());
}

// Everything that stops a seek also ends a band scan: tuning, a preset
// button, another band, switching the tuner off
void FMTuner4735::stopSeek(BandScanner::End scanEnd)
{
    _seeker.Stop();
    _scanner.Stop(scanEnd);
}

bool FMTuner4735::StartScan()
{
    if(!playing() || _receiver.BandIndex() >= TunerBands::WithButton)
        return false;

    stopSeek();
    _scanner.Start();
    return true;
}

void FMTuner4735::CancelScan()
{
    if(_scanner.Running())
        stopSeek(BandScanner::End::Cancelled);
}

void FMTuner4735::changeVolume(bool louder)
{
    _receiver.ChangeVolume(louder);
    pmLogging.LogLn("Volume: " + String(_receiver.Volume()));
}

void FMTuner4735::HandleCommand(Command cmd)
{
    if(!playing())
        return;

    const Band &band = _receiver.CurrentBand();

    switch(cmd)
    {
        case Command::StepUp:
            step(band.smallStep);
            break;
        case Command::StepDown:
            step(-(int32_t)band.smallStep);
            break;
        case Command::BigStepUp:
            step(band.bigStep);
            break;
        case Command::BigStepDown:
            step(-(int32_t)band.bigStep);
            break;
        case Command::SeekUp:
            startSeek(true);
            break;
        case Command::SeekDown:
            startSeek(false);
            break;
        case Command::SeekStop:
            stopSeek();
            pmLogging.LogLn("Seek stopped");
            DisplayInfo();
            break;
        case Command::VolumeUp:
            changeVolume(true);
            break;
        case Command::VolumeDown:
            changeVolume(false);
            break;
        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

void FMTuner4735::Loop()
{
    if(!playing())
        return;

    unsigned long now = millis();

    turnDisplayPage(now);
    updateMqtt(now);

    // While the chip searches a station it is only asked for the tune status
    if(!_seeker.Searching())
        _receiver.RefreshSignal(now);

    _seeker.Loop(now);
    _scanner.Loop(now);

    if(pollDial(now))
        return;

    // Act on a new frequency once the dial has been at rest for a moment
    if(_receiver.FrequencySettled(now))
        onNewFrequency(now);

    if(!_seeker.Searching() && isFm())
        _rds.Poll(now);
}

void FMTuner4735::turnDisplayPage(unsigned long now)
{
    if(now - _displayPageSince <= DisplayPageMs)
        return;
    _displayPageSince = now;

    _displayPage = (_displayPage + 1) % (2 + MenuClass::InfoPages);
}

void FMTuner4735::updateMqtt(unsigned long now)
{
    if(now - _lastMQTTUpdate <= MqttIntervalMs)
        return;
    _lastMQTTUpdate = now;

    _mqtt.Ensure(setupMQTT);
    if(_mqtt.Ready())
        sendMQTTState();
}

// True if the dial has changed the frequency
bool FMTuner4735::pollDial(unsigned long now)
{
    _dial.PollButton();

    int32_t steps = _dial.TakeSteps(now);
    if(steps == 0)
        return false;

    stopSeek();
    _receiver.Tune(_dial.Target(_receiver.Frequency(), steps));
    return true;
}

void FMTuner4735::onNewFrequency(unsigned long now)
{
    pmLogging.LogLn("Frequency changed to " + String(_receiver.Frequency()));

    if(TunerButtons.SavePresetButtonPressed)
        saveCurrentChannel(_presets.last);

    _rds.Restart(now);
}

// ---------------------------------------------------------------------------
// Presets
// ---------------------------------------------------------------------------

void FMTuner4735::SwitchPreset(uint8_t num)
{
    if(num >= Config::PRESET_COUNT || !_receiver.HasBand())
        return;

    pmLogging.LogLn("FMTuner::SwitchPreset to " + String(num));
    _presets.last = num;
    stopSeek();

    // A preset that was never stored starts at the band's default frequency
    const Band &band = _receiver.CurrentBand();
    uint16_t frequency = _presets.frequencies[num];
    _receiver.Tune(band.Contains(frequency) ? frequency : band.defaultFrequency);
}

void FMTuner4735::saveCurrentChannel(uint8_t preset)
{
    pmLogging.LogLn("Saving frequency " + String(_receiver.Frequency()) + " as preset " + preset);
    _presets.frequencies[preset] = _receiver.Frequency();
    _presetsVersion++;

    savePresets();
}

void FMTuner4735::savePresets()
{
    if(!_receiver.HasBand())
        return;

    pmLogging.LogLn("Save presets band " + String(_receiver.BandIndex()));
    TunerStore::SavePresets(_receiver.CurrentBand(), _presets);
}

bool FMTuner4735::SetBandPresets(const String &bandName, const uint16_t list[Config::PRESET_COUNT])
{
    int bandIndex = TunerBands::IndexOf(bandName);
    if(bandIndex < 0)
        return false;

    const Band &band = TunerBands::Get((uint8_t)bandIndex);

    BandPresets presets;
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        if(!RadioLogic::ValidPresetFrequency(list[i], band.minimum, band.maximum))
            return false;

        presets.frequencies[i] = list[i];
    }

    if(!TunerStore::SaveFrequencies(band, presets))
        return false;

    _presetsVersion++;

    // The current band also lives in memory, and that copy is what gets
    // saved when the band is left
    if(bandIndex == _receiver.BandIndex())
        replaceCurrentPresets(presets);

    return true;
}

void FMTuner4735::replaceCurrentPresets(const BandPresets &presets)
{
    // Is the radio on the frequency of the current preset button? After
    // tuning by hand it is not, and then a new list changes nothing.
    uint8_t current = _presets.last;
    uint16_t frequency = _presets.frequencies[current];
    bool onPreset = _running && frequency != 0 && _receiver.Frequency() == frequency;

    _presets = presets;
    _presets.last = current;

    if(!onPreset || _presets.frequencies[current] == frequency)
        return;

    // The frequency may only have moved to another button
    int moved = _presets.IndexOf(frequency);
    if(moved >= 0)
    {
        _presets.last = (uint8_t)moved;
        TunerStore::SavePresets(_receiver.CurrentBand(), _presets);
    }
    else if(_presets.frequencies[current] != 0)
    {
        // The button got a new frequency: follow it
        SwitchPreset(current);
    }
}

void FMTuner4735::StationsJson(JsonArray out)
{
    for(uint8_t i = 0; i < TunerBands::WithButton; i++)
    {
        const Band &band = TunerBands::Get(i);

        // The current band may hold changes that have not been saved yet
        BandPresets presets = i == _receiver.BandIndex() ? _presets : TunerStore::LoadPresets(band);

        JsonObject entry = out.add<JsonObject>();
        entry["id"] = band.name;
        entry["input"] = i + 1;
        entry["fm"] = band.IsFm();
        entry["min"] = band.minimum;
        entry["max"] = band.maximum;

        JsonArray frequencies = entry["presets"].to<JsonArray>();
        for(uint16_t frequency : presets.frequencies)
            frequencies.add(frequency);

        // What the last band scan found
        const BandCatalog &found = _scanner.Catalog(i);
        JsonObject catalog = entry["catalog"].to<JsonObject>();
        catalog["time"] = found.time;
        BandScanner::StationsJson(catalog["stations"].to<JsonArray>(), found.stations);
    }
}
