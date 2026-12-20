#include "fmtuner4735.hpp"
#include "rotary_encoder.hpp"
#include "tunerbuttons.hpp"
#include <radio_logic.h>

// RDS programme types (PTY) as used in Europe
static const char *programTypeName(uint8_t pty)
{
    static const char *names[32] = {
        "", "Nachrichten", "Aktuelles", "Information", "Sport", "Bildung", "Hörspiel", "Kultur",
        "Wissenschaft", "Unterhaltung", "Pop", "Rock", "Easy Listening", "Leichte Klassik", "Klassik", "Andere Musik",
        "Wetter", "Wirtschaft", "Kinder", "Soziales", "Religion", "Anrufsendung", "Reise", "Freizeit",
        "Jazz", "Country", "Landesmusik", "Oldies", "Folk", "Dokumentation", "Alarmtest", "Alarm"};

    return names[pty & 0x1F];
}

FMTuner4735::FMTuner4735()
{
    pmLogging.LogLn("Start Si4735 ...");

    pinMode(Pins::SI4735_RESET, OUTPUT);
    digitalWrite(Pins::SI4735_RESET, HIGH);

    _radio = new Si4735Chip();
    uint8_t adr = _radio->getDeviceI2CAddress(Pins::SI4735_RESET);
    if(adr == 0)
    {
        pmLogging.LogLn("Si4735 not found!" );
        return;
    }

    _radio->setMaxDelayPowerUp(PowerUpDelayMs);
    _radio->setup(Pins::SI4735_RESET,0,FM_FUNCTION, SI473X_ANALOG_AUDIO, XOSCEN_CRYSTAL, 0);

    // setup() has read the firmware information. The part number is the last
    // two digits as a number (35), version and revision are ASCII.
    _chipInfo = "Si47" + String(_radio->getFirmwarePN())
              + " Firmware " + String((char)_radio->getFirmwareFWMAJOR()) + "." + String((char)_radio->getFirmwareFWMINOR())
              + " Rev. " + String((char)_radio->getFirmwareCHIPREV());
    pmLogging.LogLn(_chipInfo);

    // The chip stays off until the tuner becomes the audio source
    powerDown();

    _lastRotaryCount = RotaryEncoder.GetCounter();
    _active = true;
    _lastRotaryRead = _lastRDSUpdate = _lastSignalUpdate = clockdisplaypagetimer = millis();
}

// Runs in the network task
bool FMTuner4735::setupMQTT()
{
    pmLogging.LogLn("Setting up si4735 MQTT client");

    if(!pmCommonLib.MQTTConnector.SetupSensor("Frequency", "SI4735", "frequency", "Hz", "mdi:sine-wave"))
    {
        pmLogging.LogLn("Unable to setup si4735 MQTT client");
        return false;
    }

    pmCommonLib.MQTTConnector.SetupSensor("Band", "SI4735", "", "", "mdi:radio");
    pmCommonLib.MQTTConnector.SetupSensor("BandLowerLimit", "SI4735", "frequency", "Hz", "mdi:sine-wave");
    pmCommonLib.MQTTConnector.SetupSensor("BandHighLimit", "SI4735", "frequency", "Hz", "mdi:sine-wave");
    pmCommonLib.MQTTConnector.SetupSensor("RSSI", "SI4735", "signal_strength", "dB", "mdi:radio-tower");
    pmCommonLib.MQTTConnector.SetupSensor("SNR", "SI4735", "signal_strength", "dB", "mdi:radio-tower");
    pmCommonLib.MQTTConnector.SetupSensor("RDSMSG", "SI4735", "", "", "mdi:message-processing");
    pmCommonLib.MQTTConnector.SetupSensor("Station", "SI4735", "", "", "mdi:radio");
    pmCommonLib.MQTTConnector.SetupSensor("ProgramType", "SI4735", "", "", "mdi:tag");
    pmCommonLib.MQTTConnector.SetupSensor("Audio", "SI4735", "", "", "mdi:speaker-multiple");
    pmCommonLib.MQTTConnector.SetupSensor("Multipath", "SI4735", "", "%", "mdi:signal-variant");
    pmCommonLib.MQTTConnector.SetupSensor("BandData", "SI4735", "", "", "mdi:radio-tower");

    pmCommonLib.MQTTConnector.SetupButton("StartSeek", "SI4735", "", "mdi:radio-tower");
    pmCommonLib.MQTTConnector.SetupButton("StopSeek", "SI4735", "", "mdi:radio-tower");

    pmLogging.LogLn("si4735 mqtt setup done!");

    return true;
}

void FMTuner4735::sendMQTTState()
{
    if(!bandValid())
        return;

    const Band &b = _bands[_currentBand];

    JsonDocument payload;
    payload["Frequency"] = currentFrequency;
    payload["RSSI"] = _rssi;
    payload["SNR"] = _snr;
    payload["Band"] = b.bandName;
    payload["BandLowerLimit"] = b.minimumFreq;
    payload["BandHighLimit"] = b.maximumFreq;
    payload["Preset"] = _current_station_preset;
    payload["RDSMSG"] = RDSMessage;
    payload["Station"] = RDSStationName;
    payload["ProgramType"] = programTypeName(_rdsPty);
    payload["Audio"] = b.bandType == FM_BAND_TYPE && _stereo ? "Stereo" : "Mono";
    payload["Multipath"] = _multipath;

    char str[200];
    if (b.bandType == FM_BAND_TYPE)
        snprintf(str, sizeof(str), "Smallstep %2.2d | Step %2.2d | Bw %2.2d | disableAgc %2.2d  | agcIdx %2.2d | agcNdx %2.2d | avcIdx %2.2d", tabFmStep[0], tabFmStep[b.currentStepIdx], bandwidthFM[b.bandwidthIdx].idx, b.disableAgc, b.agcIdx, b.agcNdx, b.avcIdx );
    else
        snprintf(str, sizeof(str), "Smallstep %2.2d | Step %2.2d | Bw %2.2d | disableAgc %2.2d  | agcIdx %2.2d | agcNdx %2.2d | avcIdx %2.2d", tabAmStep[0], tabAmStep[b.currentStepIdx], bandwidthAM[b.bandwidthIdx].idx, b.disableAgc, b.agcIdx, b.agcNdx, b.avcIdx );

    payload["BandData"] = String(str);

    Mqtt::Publish(payload, "SI4735");
}

void FMTuner4735::SelectBand(uint8_t band)
{
    if(band >= BandCount)
    {
        pmLogging.LogLn("Invalid band " + String(band));
        return;
    }

    _requestedBand = band;

    if(_running && band != _currentBand)
        applyBand(band);
}

uint8_t FMTuner4735::Start()
{
    if(!_active)
        return 0;

    pmLogging.LogLn("FMTuner start ...");

    SignalIndicator.SetRange(0, SignalMeterMax);
    TuningIndicator.SetRange(-TuningMeterMaxOffset, TuningMeterMaxOffset);

    // Stop() powers the chip down, which loses all settings: apply the band again
    _running = true;
    applyBand(_requestedBand);

    _lastRotaryCount = RotaryEncoder.GetCounter();
    // A press from before the tuner was started does not count
    RotaryEncoder.TakeSwitchPress();

    DisplayInfo();

    return _current_station_preset;
}

void FMTuner4735::Stop()
{
    if(!_active || !_running)
        return;

    pmLogging.LogLn("FMTuner stop ...");

    stopSeek();
    SavePresets();

    powerDown();
    _running = false;

    // No station any more: signal to the start, tuning to the middle
    _rssi = _snr = 0;
    _freqOffset = 0;
    updateMeters();
}

void FMTuner4735::powerDown()
{
    if(_chipOn)
        _radio->setAudioMute(true);

    _radio->powerDown();
    _radio->ForgetMode();
    _chipOn = false;
}

// Configures the chip for a band and tunes to the last used preset of it
void FMTuner4735::applyBand(uint8_t bandIdx)
{
    if(!_active || bandIdx >= BandCount)
        return;

    stopSeek();
    pmLogging.LogLn("Switch to band " + String(bandIdx));

    // Keep the presets of the band we are leaving
    if(bandValid() && _currentBand != bandIdx)
        SavePresets();

    const Band &b = _bands[bandIdx];

    // Quiet while the chip changes mode and retunes. Changing between FM and
    // AM powers the chip down and up again, which also unmutes it.
    if(_chipOn)
        _radio->setAudioMute(true);

    if (b.bandType == FM_BAND_TYPE)
    {
        pmLogging.LogLn("... FM Mode band " + String(b.bandName));

        _radio->setFM(b.minimumFreq, b.maximumFreq, b.currentFreq, tabFmStep[b.currentStepIdx]);
        _chipOn = true;
        _radio->setAudioMute(true);

        _radio->setFmBandwidth(bandwidthFM[b.bandwidthIdx].idx);
        _radio->setFmSoftMuteMaxAttenuation(0);
        _radio->setFmStereoOn();
        _radio->setFMDeEmphasis(1);             // 50 us, as used in Europe
        // Groups with corrected bit errors are accepted, uncorrectable ones are not
        _radio->setRdsConfig(1, 2, 2, 2, 2);
        _radio->setFifoCount(1);

        _seekSpacing = tabFmStep[0];
        _radio->setSeekFmLimits(b.minimumFreq, b.maximumFreq);
        _radio->setSeekFmSpacing(_seekSpacing);
        _radio->setSeekFmRssiThreshold(FmSeekRssi);
        _radio->setSeekFmSNRThreshold(FmSeekSnr);

        _smallstep = tabFmStep[0];
        _step = tabFmStep[1];

        // The dial starts on the 100 kHz raster of the stations
        _dialCoarseStep = tabFmStep[0];
        _dialFineStep = FmFineStep;
        _dialFine = false;
    }
    else
    {
        pmLogging.LogLn("... AM Mode band " + String(b.bandName));

        _radio->setAM(b.minimumFreq, b.maximumFreq, b.currentFreq, tabAmStep[b.currentStepIdx]);
        _chipOn = true;
        _radio->setAudioMute(true);

        // Tuning capacitor: automatic on LW and MW, fixed on SW. This has to
        // come after setAM(), which resets the value when it powers the chip up.
        _radio->setTuneFrequencyAntennaCapacitor((b.bandType == MW_BAND_TYPE || b.bandType == LW_BAND_TYPE) ? 0 : 1);

        _radio->setBandwidth(bandwidthAM[b.bandwidthIdx].idx, 1);
        _radio->setAmSoftMuteMaxAttenuation(b.softMuteMaxAttenuation); // Soft Mute for AM or SSB
        _radio->setAutomaticGainControl(b.disableAgc, b.agcNdx);
        _radio->setAvcAmMaxGain(b.avcIdx);

        _seekSpacing = tabAmStep[b.currentStepIdx];
        _radio->setSeekAmLimits(b.minimumFreq, b.maximumFreq);
        _radio->setSeekAmSpacing(_seekSpacing);

        // The dial tunes in 1 kHz steps, the keys in steps of the channel raster
        _smallstep = tabAmStep[0];
        _step = tabAmStep[b.currentStepIdx];

        // The dial starts fine, as before. Its button changes to the raster.
        _dialCoarseStep = _step;
        _dialFineStep = tabAmStep[0];
        _dialFine = true;
    }

    _radio->setVolume(_volume);

    _currentBand = (int8_t)bandIdx;

    setDialRange();

    LoadPresets();

    SwitchPreset(_current_station_preset);

    // Tuning to the preset is not a manual frequency change
    previousFrequency = currentFrequency;

    clearRDS();
    _radio->setAudioMute(false);

    sendMQTTState();
}

uint16_t FMTuner4735::setFrequency(int32_t freq)
{
    if(!_active || !bandValid())
        return currentFrequency;

    const Band &b = _bands[_currentBand];

    uint16_t wrapped = RadioLogic::WrapFrequency(freq, b.minimumFreq, b.maximumFreq);

    _radio->setFrequency(wrapped);
    currentFrequency = wrapped;
    FrequencyIndicator.SetValue(currentFrequency);
    _frequencyChangedAt = millis();

    return currentFrequency;
}

void FMTuner4735::TuneTo(uint16_t frequency)
{
    if(!_active || !_running || !bandValid())
        return;

    const Band &b = _bands[_currentBand];
    if(frequency < b.minimumFreq || frequency > b.maximumFreq)
        return;

    stopSeek();
    setFrequency(frequency);
}

bool FMTuner4735::TakeRdsTime(time_t &utc)
{
    if(!_rdsUtcPending)
        return false;

    _rdsUtcPending = false;
    utc = (time_t)_rdsUtc;
    return true;
}

void FMTuner4735::WebState(JsonObject out)
{
    out["type"] = "tuner";
    out["ok"] = _active;

    if(!bandValid())
        return;

    const Band &b = _bands[_currentBand];

    out["band"] = b.bandName;
    out["fm"] = b.bandType == FM_BAND_TYPE;
    out["frequency"] = currentFrequency;
    out["min"] = b.minimumFreq;
    out["max"] = b.maximumFreq;
    out["rssi"] = _rssi;
    out["snr"] = _snr;
    out["rds"] = RDSMessage;
    out["station"] = RDSStationName;
    out["pty"] = programTypeName(_rdsPty);
    if(_rdsPi != 0)
    {
        char pi[5];
        snprintf(pi, sizeof(pi), "%04X", _rdsPi);
        out["pi"] = pi;
    }
    out["rdsTime"] = RDSTime;
    out["stereo"] = _stereo;
    out["blend"] = _blend;
    out["multipath"] = _multipath;
    out["offset"] = _freqOffset;

    // AM: the tuning capacitor, and on LW and MW, where the chip tunes the
    // ferrite rod, the inductance of the rod that follows from it
    if(b.bandType != FM_BAND_TYPE)
    {
        uint32_t cap = RadioLogic::AntennaCapacitance(_antCap);
        bool tuned = b.bandType == MW_BAND_TYPE || b.bandType == LW_BAND_TYPE;

        out["antcap"] = _antCap;
        out["antcapPf"] = (cap + 50) / 100 / 10.0f;
        out["antL"] = tuned ? RadioLogic::ResonantInductance(currentFrequency, cap) : 0;
    }

    out["chip"] = _chipInfo;
    out["seek"] = _seekmode == Seek::Off ? 0 : (_seekmode == Seek::Up ? 1 : -1);
    out["scan"] = _scan != Scan::Off;
    out["volume"] = _volume;
    out["volumeMax"] = 63;
    out["preset"] = _current_station_preset;

    JsonArray presets = out["presets"].to<JsonArray>();
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        presets.add(_station_presets[i]);
}

void FMTuner4735::step(int32_t delta)
{
    stopSeek();
    setFrequency((int32_t)currentFrequency + delta);
}

void FMTuner4735::startSeek(Seek direction)
{
    pmLogging.LogLn(direction == Seek::Up ? "Start seek up" : "Start seek down");

    stopSeek();
    _seekmode = direction;
    seekNext(millis());
}

// Lets the chip search the next station. It judges a channel by signal level,
// signal to noise ratio and frequency offset, and wraps around at the band end.
void FMTuner4735::seekNext(unsigned long now)
{
    if(!bandValid())
        return;

    const Band &b = _bands[_currentBand];

    // The chip steps in units of the channel raster, so start on it
    uint16_t start = RadioLogic::SnapToRaster(currentFrequency, _seekSpacing, b.minimumFreq, b.maximumFreq);
    if(start != currentFrequency)
        setFrequency(start);

    // Clear the "tune complete" flag of the last tune, the end of the search sets it again
    _radio->getStatus(1, 0);
    _radio->seekStation(_seekmode == Seek::Up ? 1 : 0, 1);

    _seekSearching = true;
    _seekHolding = false;
    _seekSearchSince = _seekPollTimer = now;
}

// Ends the scan and stays on the current frequency
void FMTuner4735::stopSeek()
{
    if(_seekSearching)
    {
        // Cancel the search of the chip and take over where it got to
        _radio->getStatus(1, 1);
        currentFrequency = _radio->StatusFrequency();
        FrequencyIndicator.SetValue(currentFrequency);
        _frequencyChangedAt = millis();
        _seekSearching = false;
    }

    _seekHolding = false;
    _seekmode = Seek::Off;

    // Everything that stops a seek also ends a band scan: tuning, a preset
    // button, another band, switching the tuner off
    if(_scan != Scan::Off)
        finishScan(_scanStopAs);
}

// ---------------------------------------------------------------------------
// Band scan
// ---------------------------------------------------------------------------

bool FMTuner4735::StartScan()
{
    if(!_active || !_running || !bandValid() || _currentBand >= EditableBands)
        return false;

    stopSeek();

    const Band &b = _bands[_currentBand];
    pmLogging.LogLn("Band scan of " + String(b.bandName) + " started");

    _scanBand = _currentBand;
    _scanReturnFreq = currentFrequency;
    _scanEntries.clear();
    _scanResult = ScanEnd::None;
    _scanStopAs = ScanEnd::Interrupted;

    // Channel by channel from the lower end of the band. Quiet in between,
    // every channel would be a burst of noise.
    _presetsVersion++;
    _radio->setAudioMute(true);
    scanStep(RadioLogic::SnapToRaster(b.minimumFreq, _seekSpacing, b.minimumFreq, b.maximumFreq));
    return true;
}

void FMTuner4735::CancelScan()
{
    if(_scan == Scan::Off)
        return;

    _scanStopAs = ScanEnd::Cancelled;
    stopSeek();
}

// Tunes to a channel, scanLoop() measures it once the chip has settled.
// This is not a manual frequency change.
void FMTuner4735::scanStep(uint16_t frequency)
{
    setFrequency(frequency);
    previousFrequency = currentFrequency;

    _scan = Scan::Searching;
    _scanStepAt = millis();
}

// On to the next channel of the raster, or the end of the band
void FMTuner4735::scanNext()
{
    const Band &b = _bands[_currentBand];
    uint32_t next = (uint32_t)currentFrequency + _seekSpacing;

    if(next > b.maximumFreq || _scanEntries.size() >= CatalogMax)
        finishScan(ScanEnd::Done);
    else
        scanStep((uint16_t)next);
}

// The scan measures every channel itself. The search of the chip is faster,
// but it skipped different stations on every run, strong ones included.
void FMTuner4735::scanLoop(unsigned long now)
{
    if(_scan == Scan::Off || !bandValid())
        return;

    const Band &b = _bands[_currentBand];
    bool fm = b.bandType == FM_BAND_TYPE;

    if(_scan == Scan::Searching)
    {
        if(now - _scanStepAt < (fm ? ScanSettleFmMs : ScanSettleAmMs))
            return;

        readSignal();
        _lastSignalUpdate = now;
        updateMeters();

        // A station next to the channel also has level, but is off centre
        bool station = fm ? (_rssi >= FmSeekRssi && _snr >= FmSeekSnr && abs(_freqOffset) <= FmSeekMaxOffset)
                          : (_rssi >= AmSeekRssi && _snr >= AmSeekSnr);

        // A strong station is also heard on the channel beside it: the
        // better one of two neighbours is the station
        if(station && !_scanEntries.empty() && (uint32_t)_scanEntries.back().freq + _seekSpacing == currentFrequency)
        {
            if(_snr > _scanEntries.back().snr)
            {
                _scanEntries.pop_back();
                _presetsVersion++;
            }
            else
            {
                station = false;
            }
        }

        if(!station)
        {
            scanNext();
            return;
        }

        // Stay for a moment: FM stations send their name
        clearRDS();
        _radio->ForgetStationName();
        _radio->setAudioMute(false);
        _lastRDSUpdate = now;
        _scanName = "";
        _scanRdsSeen = false;
        _scanListenSince = _scanNameSince = now;
        _scan = Scan::Listening;
        return;
    }

    // Listening
    unsigned long listened = now - _scanListenSince;
    bool done;

    if(fm)
    {
        if(RDSStationName != _scanName)
        {
            _scanName = RDSStationName;
            _scanNameSince = now;
        }

        bool complete = _radio->StationNameComplete();

        // Does the station send RDS at all? (The status of the first moment
        // may still be the one of the station before.)
        if(listened > 500UL && _radio->getRdsSync())
            _scanRdsSeen = true;

        done = (complete && _scanName.length() > 0 && now - _scanNameSince >= ScanNameSettleMs)
            || listened >= (_scanRdsSeen ? ScanListenMaxMs : ScanListenNoRdsMs);

        // Half a name is worse than none
        if(done && !complete)
            _scanName = "";
    }
    else
    {
        done = listened >= ScanListenAmMs;
    }

    if(!done)
        return;

    readSignal();
    _lastSignalUpdate = now;

    // A burst of noise can pass the first measurement. What is not a
    // station any more after listening does not go into the catalogue.
    if(fm ? (_rssi < FmSeekRssi || _snr < FmSeekSnr) : (_rssi < AmSeekRssi || _snr < AmSeekSnr))
    {
        _radio->setAudioMute(true);
        scanNext();
        return;
    }

    RadioLogic::CatalogEntry entry;
    entry.freq = currentFrequency;
    entry.rssi = _rssi;
    entry.snr = _snr;
    memset(entry.name, 0, sizeof(entry.name));
    memcpy(entry.name, _scanName.c_str(), std::min<size_t>(_scanName.length(), sizeof(entry.name)));

    _scanEntries.push_back(entry);
    _presetsVersion++;

    pmLogging.LogLn("Band scan: " + String(entry.freq) + " RSSI: " + String(entry.rssi) + " SNR: " + String(entry.snr) + " " + _scanName);

    _radio->setAudioMute(true);
    scanNext();
}
// Only a complete scan replaces the catalogue of the band
void FMTuner4735::finishScan(ScanEnd result)
{
    if(_scan == Scan::Off)
        return;

    _scan = Scan::Off;
    _scanStopAs = ScanEnd::Interrupted;

    uint8_t band = (uint8_t)_scanBand;

    if(result == ScanEnd::Done)
    {
        // Without a valid clock the catalogue has no date
        time_t t = time(nullptr);

        _catalog[band] = _scanEntries;
        _catalogTime[band] = t > 1704067200 ? (uint32_t)t : 0;
        _catalogLoaded[band] = true;

        // It stays usable until the next restart even if it could not be stored
        if(!storeCatalog(band))
            result = ScanEnd::NotSaved;
    }

    pmLogging.LogLn("Band scan ended (" + String((int)result) + "), " + String(_scanEntries.size()) + " stations");

    _scanEntries.clear();
    _scanResult = result;
    _presetsVersion++;

    // Back to where the radio was
    if(bandValid() && _currentBand == band)
    {
        setFrequency(_scanReturnFreq);
        previousFrequency = currentFrequency;
        clearRDS();
        _lastRDSUpdate = millis();
        _radio->setAudioMute(false);
    }
}

void FMTuner4735::loadCatalog(uint8_t bandIdx)
{
    if(bandIdx >= EditableBands || _catalogLoaded[bandIdx])
        return;

    _catalogLoaded[bandIdx] = true;

    const Band &b = _bands[bandIdx];

    Preferences prefs;
    String prefname = "radio_tuner_" + String(b.bandName);
    if(!prefs.begin(prefname.c_str(), false))
        return;

    size_t size = prefs.isKey("CATALOG") ? prefs.getBytesLength("CATALOG") : 0;
    if(size >= RadioLogic::CatalogHeaderSize && size <= RadioLogic::CatalogHeaderSize + CatalogMax * RadioLogic::CatalogEntrySize)
    {
        std::vector<uint8_t> data(size);
        std::vector<RadioLogic::CatalogEntry> entries(CatalogMax);
        uint32_t when = 0;

        if(prefs.getBytes("CATALOG", data.data(), size) == size)
        {
            int count = RadioLogic::CatalogUnpack(data.data(), size, b.minimumFreq, b.maximumFreq, entries.data(), CatalogMax, when);
            if(count >= 0)
            {
                entries.resize(count);
                _catalog[bandIdx] = std::move(entries);
                _catalogTime[bandIdx] = when;
            }
        }
    }

    prefs.end();
}

bool FMTuner4735::storeCatalog(uint8_t bandIdx)
{
    const std::vector<RadioLogic::CatalogEntry> &entries = _catalog[bandIdx];

    std::vector<uint8_t> data(RadioLogic::CatalogHeaderSize + entries.size() * RadioLogic::CatalogEntrySize);
    size_t size = RadioLogic::CatalogPack(entries.data(), (uint8_t)entries.size(), _catalogTime[bandIdx], data.data(), data.size());

    Preferences prefs;
    String prefname = "radio_tuner_" + String(_bands[bandIdx].bandName);
    if(size == 0 || !prefs.begin(prefname.c_str(), false))
    {
        pmLogging.LogLn("Could not open " + prefname + " for the catalogue");
        return false;
    }

    bool ok = prefs.putBytes("CATALOG", data.data(), size) == size;
    prefs.end();

    if(!ok)
        pmLogging.LogLn("Could not store the catalogue of " + String(_bands[bandIdx].bandName));

    return ok;
}

// One station is [frequency, RSSI, SNR, name]
void FMTuner4735::catalogJson(JsonArray out, const std::vector<RadioLogic::CatalogEntry> &entries)
{
    for(const RadioLogic::CatalogEntry &e : entries)
    {
        char name[17];
        RadioLogic::RdsNameToUtf8(e.name, sizeof(e.name), name, sizeof(name));

        JsonArray station = out.add<JsonArray>();
        station.add(e.freq);
        station.add(e.rssi);
        station.add(e.snr);
        station.add(String(name));
    }
}

void FMTuner4735::ScanJson(JsonObject out)
{
    static const char *states[] = {"idle", "done", "cancelled", "cancelled", "failed", "nosave"};

    out["band"] = (_scanBand >= 0 && _scanBand < EditableBands) ? _bands[_scanBand].bandName : "";
    out["state"] = _scan != Scan::Off ? "running" : states[(uint8_t)_scanResult];

    catalogJson(out["stations"].to<JsonArray>(), _scanEntries);
}

// Seek works as a scan: the chip searches the next station, the tuner stays
// there for a while, then the chip searches on. "Stop seek" keeps the station.
void FMTuner4735::seekLoop(unsigned long now)
{
    if(_seekmode == Seek::Off || now - _seekPollTimer < SeekPollMs)
        return;

    _seekPollTimer = now;

    if(_seekHolding)
    {
        if(now - _seekHoldSince >= SeekHoldMs)
            seekNext(now);
        return;
    }

    if(!_seekSearching)
        return;

    // Follow the search on the dial
    _radio->getStatus(0, 0);
    uint16_t frequency = _radio->StatusFrequency();
    if(frequency != currentFrequency)
    {
        currentFrequency = frequency;
        FrequencyIndicator.SetValue(currentFrequency);
        _frequencyChangedAt = now;
    }

    if(!_radio->getTuneCompleteTriggered())
    {
        if(now - _seekSearchSince > SeekTimeoutMs)
        {
            pmLogging.LogLn("Seek: gave up");
            stopSeek();
        }
        return;
    }

    bool found = _radio->getStatusValid();

    // Acknowledge the end of the search
    _radio->getStatus(1, 0);
    _seekSearching = false;

    if(!found)
    {
        // The chip went through the whole band without finding anything
        pmLogging.LogLn("Seek: no station found");
        stopSeek();
        return;
    }

    readSignal();
    updateMeters();
    pmLogging.LogLn("Seek: station at " + String(currentFrequency) + " RSSI: " + String(_rssi) + " SNR: " + String(_snr));

    _seekHolding = true;
    _seekHoldSince = now;
}

void FMTuner4735::readSignal()
{
    _radio->getCurrentReceivedSignalQuality();
    _rssi = _radio->getCurrentRSSI();
    _snr = _radio->getCurrentSNR();

    // The chip reports these for FM only
    if(bandValid() && _bands[_currentBand].bandType == FM_BAND_TYPE)
    {
        _stereo = _radio->getCurrentPilot();
        _blend = _radio->getCurrentStereoBlend();
        _multipath = _radio->getCurrentMultipath();
        _freqOffset = (int8_t)_radio->getCurrentSignedFrequencyOffset();
        _antCap = 0;
    }
    else
    {
        _stereo = false;
        _blend = _multipath = 0;
        _freqOffset = 0;

        // The tune status holds the tuning capacitor the chip has chosen
        _radio->getStatus(0, 0);
        _antCap = _radio->getAntennaTuningCapacitor();
    }
}

// Signal meter: field strength. Tuning meter: where the dial is relative to
// the station, in the middle when it is tuned exactly.
void FMTuner4735::updateMeters()
{
    SignalIndicator.SetValue(_rssi);

    // The chip reports the offset of the station from the tuned frequency:
    // tuned too low gives a positive offset, the needle goes to "-".
    // (_freqOffset is 0 on AM, where the chip does not measure it.)
    TuningIndicator.SetValue(_rssi >= TuningMeterMinRssi ? -_freqOffset : 0);
}

// The frequency meter follows the scales printed on it. The short wave
// scales are not those of the bands here, there it runs over the whole band.
void FMTuner4735::setDialRange()
{
    const Band &b = _bands[_currentBand];

    switch(b.bandType)
    {
        case FM_BAND_TYPE:
            FrequencyIndicator.SetScale(Meters::FREQUENCY_FM_SCALE, sizeof(Meters::FREQUENCY_FM_SCALE) / sizeof(Meters::FREQUENCY_FM_SCALE[0]));
            break;
        case MW_BAND_TYPE:
            FrequencyIndicator.SetRange(DialMwMin, DialMwMax);
            break;
        case LW_BAND_TYPE:
            FrequencyIndicator.SetRange(DialLwMin, DialLwMax);
            break;
        default:
            FrequencyIndicator.SetRange(b.minimumFreq, b.maximumFreq);
            break;
    }
}

void FMTuner4735::DisplayInfo()
{
    pmLogging.LogLn("Radio info:");

    if(!_active)
    {
        pmLogging.LogLn(" -- inactive --");
        return;
    }

    if(!_running || !bandValid())
    {
        pmLogging.LogLn(" -- not running --");
        return;
    }

    const Band &b = _bands[_currentBand];

    String line = "You are tuned on ";
    if (b.bandType == FM_BAND_TYPE)
    {
        line += String(currentFrequency / 100.0, 2) + "MHz ";
        line += _stereo ? "STEREO" : "MONO";
        line += " (Blend " + String(_blend) + "% Multipath " + String(_multipath) + "% Offset " + String(_freqOffset) + "kHz)";
    }
    else
    {
        line += String(currentFrequency) + "kHz";
    }
    line += " [SNR:" + String(_snr) + "dB Signal:" + String(_rssi) + "dBuV]";
    pmLogging.LogLn(line);

    pmLogging.LogLn("Volume: " + String(_volume));

    if(TunerButtons.SavePresetButtonPressed)
        pmLogging.LogLn("Preset save mode is: on");
    else
        pmLogging.LogLn("Preset save mode is: off");

    if(RDSMessage.length() > 0)
        pmLogging.LogLn("RDS Msg: " + RDSMessage);

    if(RDSStationName.length() > 0)
        pmLogging.LogLn("RDS Station: " + RDSStationName);

    if(RDSTime.length() > 0)
        pmLogging.LogLn("RDS Time: " + RDSTime);

    if(_rdsPi != 0)
        pmLogging.LogLn("RDS PI: " + String(_rdsPi, HEX) + " PTY: " + String(_rdsPty) + " " + programTypeName(_rdsPty));

    pmLogging.LogLn("Chip: " + _chipInfo);

    pmLogging.LogLn("Presets for band " + String(b.bandName));

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        pmLogging.LogLn("Preset " + String(i) + ": " + String(_station_presets[i]));
}

String FMTuner4735::GetFreqDisplayText()
{
    if(!_active)
        return "No tuner!";

    if(bandValid() && _bands[_currentBand].bandType == FM_BAND_TYPE)
        return String((double)currentFrequency / 100.0, 2);

    return String(currentFrequency);
}

String FMTuner4735::GetClockDisplayText()
{
    if(!_active)
    {
        return "Tuner not found!";
    }

    if(clockdisplaypage == 1 || _seekmode != Seek::Off)
    {
        return RDSMessage;
    }

    if(clockdisplaypage > 1)
    {
        return Menu.GetLine(-(clockdisplaypage-1), 0);
    }

    String t = GetFreqDisplayText() + "  RSSI: " + String(_rssi) + " ";
    if(t.length() > 16)
        t = t.substring(0,16);

    return t;
}

void FMTuner4735::SwitchPreset(uint8_t num)
{
    if(num >= Config::PRESET_COUNT || !bandValid())
        return;

    pmLogging.LogLn("FMTuner::SwitchPreset to " + String(num));
    _current_station_preset = num;
    stopSeek();

    // A preset that was never stored starts at the band's default frequency
    const Band &b = _bands[_currentBand];
    uint16_t freq = _station_presets[num];
    if(freq < b.minimumFreq || freq > b.maximumFreq)
        freq = b.currentFreq;

    setFrequency(freq);
}

void FMTuner4735::SaveCurrentChannel(uint8_t preset)
{
    if(preset >= Config::PRESET_COUNT)
        return;

    pmLogging.LogLn("Saving frequency " + String(currentFrequency)+ " as preset " + preset);
    _station_presets[preset] = currentFrequency;
    _presetsVersion++;

    SavePresets();
}

// Presets of any band as they are stored, without touching the current band
void FMTuner4735::readBandPresets(uint8_t bandIdx, uint16_t out[Config::PRESET_COUNT], uint8_t *lastPreset)
{
    const Band &b = _bands[bandIdx];

    // A band that was never saved has its default frequency on the first button
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        out[i] = 0;
    out[0] = b.currentFreq;
    if(lastPreset != nullptr)
        *lastPreset = 0;

    Preferences _prefs;
    String prefname = "radio_tuner_" + String(b.bandName);
    if(!_prefs.begin(prefname.c_str(), false))
    {
        pmLogging.LogLn("unable to open preferences");
        return;
    }

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String key = "PRESET_" + String(i);
        out[i] = _prefs.getUShort(key.c_str(), out[i]);
    }

    if(lastPreset != nullptr)
    {
        uint16_t last = _prefs.getUShort("LASTPRESET", 0);
        *lastPreset = last < Config::PRESET_COUNT ? (uint8_t)last : 0;
    }

    _prefs.end();
}

// lastPreset < 0: leave the stored "last used preset" alone
bool FMTuner4735::writeBandPresets(uint8_t bandIdx, const uint16_t list[Config::PRESET_COUNT], int lastPreset)
{
    const Band &b = _bands[bandIdx];

    Preferences _prefs;
    String prefname = "radio_tuner_" + String(b.bandName);
    if(!_prefs.begin(prefname.c_str(), false))
    {
        pmLogging.LogLn("Could not open preset file " + prefname);
        return false;
    }

    // Only changed values are written, to spare the flash
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String key = "PRESET_" + String(i);
        if(!_prefs.isKey(key.c_str()) || _prefs.getUShort(key.c_str(), 0) != list[i])
            _prefs.putUShort(key.c_str(), list[i]);
    }

    if(lastPreset >= 0 && (!_prefs.isKey("LASTPRESET") || _prefs.getUShort("LASTPRESET", 0) != lastPreset))
        _prefs.putUShort("LASTPRESET", (uint16_t)lastPreset);

    _prefs.end();
    return true;
}

void FMTuner4735::StationsJson(JsonArray out)
{
    for(uint8_t i = 0; i < EditableBands; i++)
    {
        const Band &b = _bands[i];

        uint16_t stored[Config::PRESET_COUNT];
        const uint16_t *list = stored;

        // The current band may hold changes that have not been saved yet
        if(i == _currentBand)
            list = _station_presets;
        else
            readBandPresets(i, stored, nullptr);

        JsonObject band = out.add<JsonObject>();
        band["id"] = b.bandName;
        band["input"] = i + 1;
        band["fm"] = b.bandType == FM_BAND_TYPE;
        band["min"] = b.minimumFreq;
        band["max"] = b.maximumFreq;

        JsonArray presets = band["presets"].to<JsonArray>();
        for(uint8_t n = 0; n < Config::PRESET_COUNT; n++)
            presets.add(list[n]);

        // What the last band scan found
        loadCatalog(i);
        JsonObject catalog = band["catalog"].to<JsonObject>();
        catalog["time"] = _catalogTime[i];
        catalogJson(catalog["stations"].to<JsonArray>(), _catalog[i]);
    }
}

int FMTuner4735::BandIndex(const String &bandName) const
{
    for(uint8_t i = 0; i < EditableBands; i++)
    {
        if(bandName == _bands[i].bandName)
            return i;
    }

    return -1;
}

bool FMTuner4735::SetBandPresets(const String &bandName, const uint16_t list[Config::PRESET_COUNT])
{
    int bandIdx = BandIndex(bandName);
    if(bandIdx < 0)
        return false;

    const Band &b = _bands[bandIdx];
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        if(!RadioLogic::ValidPresetFrequency(list[i], b.minimumFreq, b.maximumFreq))
            return false;
    }

    if(!writeBandPresets((uint8_t)bandIdx, list, -1))
        return false;

    _presetsVersion++;

    // The current band also lives in memory, and that copy is what gets
    // saved when the band is left
    if(bandIdx == _currentBand)
    {
        // Is the radio on the frequency of the current preset button? After
        // tuning by hand it is not, and then a new list changes nothing.
        uint16_t playing = _station_presets[_current_station_preset];
        bool onPreset = _running && playing != 0 && currentFrequency == playing;

        for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
            _station_presets[i] = list[i];

        if(onPreset && list[_current_station_preset] != playing)
        {
            // The frequency may only have moved to another button
            int moved = -1;
            for(uint8_t i = 0; i < Config::PRESET_COUNT && moved < 0; i++)
            {
                if(list[i] == playing)
                    moved = i;
            }

            if(moved >= 0)
            {
                _current_station_preset = (uint8_t)moved;
                writeBandPresets((uint8_t)bandIdx, _station_presets, _current_station_preset);
            }
            else if(list[_current_station_preset] != 0)
            {
                // The button got a new frequency: follow it
                SwitchPreset(_current_station_preset);
            }
        }
    }

    return true;
}

void FMTuner4735::LoadPresets()
{
    if(!bandValid())
        return;

    pmLogging.LogLn("Load presets for band " + String(_currentBand));

    readBandPresets((uint8_t)_currentBand, _station_presets, &_current_station_preset);
}

void FMTuner4735::SavePresets()
{
    if(!bandValid())
        return;

    pmLogging.LogLn("Save presets band " + String(_currentBand));

    writeBandPresets((uint8_t)_currentBand, _station_presets, _current_station_preset);
}

static String UpdateRDSMessage(const String &oldmsg, const char *newmsg)
{
    if(newmsg == NULL)
        return oldmsg;

    String newstr = String(newmsg);
    newstr.trim();

    if(oldmsg.length() == 0)
        return newstr;

    if(newstr.length() > oldmsg.length())
        return newstr;

    if(oldmsg.endsWith(newstr) || oldmsg.startsWith(newstr))
        return oldmsg;

    return newstr;
}

void FMTuner4735::clearRDS()
{
    RDSMessage.clear();
    RDSStationName.clear();
    RDSTime.clear();
    _rdsPi = 0;
    _rdsPty = 0;
    _rdsUtcPending = false;
}

void FMTuner4735::checkRDS()
{
    _radio->getRdsStatus();
    if (_radio->getRdsReceived())
    {
        if (_radio->getRdsSync() && _radio->getRdsSyncFound())
        {
            String msg = UpdateRDSMessage(RDSMessage, _radio->getRdsText2A());
            if(msg != "")
                RDSMessage = msg;

            String stationname = UpdateRDSMessage(RDSStationName, _radio->getRdsText0A());
            if(stationname != "")
                RDSStationName = stationname;

            String time = UpdateRDSMessage(RDSTime, _radio->getRdsTime());
            if(time != "")
                RDSTime = time;

            // Every group carries the station's identification and programme type
            _rdsPi = _radio->RdsBlockA();
            _rdsPty = _radio->getRdsProgramType();

            // Clock time, sent once a minute
            // (a date before 2024 is a station with a wrong clock)
            int64_t utc;
            if(RadioLogic::RdsClockTimeToUtc(_radio->RdsBlockB(), _radio->RdsBlockC(), _radio->RdsBlockD(), utc) && utc > 1704067200LL)
            {
                _rdsUtc = utc;
                _rdsUtcPending = true;
            }
        }
    }
}

void FMTuner4735::HandleCommand(Command cmd)
{
    if(!_active || !_running)
        return;

    switch(cmd)
    {
        case Command::StepUp:
            step(_smallstep);
            pmLogging.LogLn("Frequency up " + String(_smallstep));
            break;
        case Command::StepDown:
            step(-(int32_t)_smallstep);
            pmLogging.LogLn("Frequency down " + String(_smallstep));
            break;
        case Command::BigStepUp:
            step(_step);
            pmLogging.LogLn("Frequency up " + String(_step));
            break;
        case Command::BigStepDown:
            step(-(int32_t)_step);
            pmLogging.LogLn("Frequency down " + String(_step));
            break;
        case Command::SeekUp:
            startSeek(Seek::Up);
            break;
        case Command::SeekDown:
            startSeek(Seek::Down);
            break;
        case Command::SeekStop:
            stopSeek();
            pmLogging.LogLn("Seek stopped");
            DisplayInfo();
            break;
        case Command::VolumeUp:
            _radio->volumeUp();
            _volume = _radio->getVolume();
            pmLogging.LogLn("Volume: " + String(_volume));
            break;
        case Command::VolumeDown:
            _radio->volumeDown();
            _volume = _radio->getVolume();
            pmLogging.LogLn("Volume: " + String(_volume));
            break;
        default:
            break;
    }
}

void FMTuner4735::Loop()
{
    if(!_active || !_running || !bandValid())
        return;

    unsigned long now = millis();

    if((now - clockdisplaypagetimer) > 15000UL)
    {
        clockdisplaypage++;
        if(clockdisplaypage >= 2 + Menu.InfoPages)
            clockdisplaypage = 0;

        clockdisplaypagetimer = now;
    }

    if(now - _lastMQTTUpdate > 5000UL)
    {
        _lastMQTTUpdate = now;

        _mqtt.Ensure(setupMQTT);
        if(_mqtt.Ready())
            sendMQTTState();
    }

    // While the chip searches a station it is only asked for the tune status
    if(!_seekSearching && now - _lastSignalUpdate > SignalPollMs)
    {
        readSignal();
        updateMeters();
        _lastSignalUpdate = now;
    }

    seekLoop(now);
    scanLoop(now);

    // The button of the dial changes between coarse and fine tuning
    if(RotaryEncoder.TakeSwitchPress())
    {
        _dialFine = !_dialFine;
        pmLogging.LogLn(String("Dial tunes ") + (_dialFine ? "fine, step " : "coarse, step ") + String(_dialFine ? _dialFineStep : _dialCoarseStep));
    }

    // The dial tunes
    if(now - _lastRotaryRead > 100UL)
    {
        _lastRotaryRead = now;
        int64_t rotary = RotaryEncoder.GetCounter();
        if(rotary != _lastRotaryCount)
        {
            // Turning faster makes bigger steps
            int32_t clicks = (int32_t)(rotary - _lastRotaryCount);
            int32_t steps = clicks / 5;
            if(steps == 0)
                steps = clicks > 0 ? 1 : -1;

            _lastRotaryCount = rotary;

            // Coarse steps go from channel to channel, also after fine
            // tuning has left the raster
            stopSeek();
            setFrequency(RadioLogic::StepOnRaster(currentFrequency, _dialFine ? _dialFineStep : _dialCoarseStep, steps));
            return;
        }
    }

    // Act on a new frequency once the dial has been at rest for a moment
    if(previousFrequency != currentFrequency && now - _frequencyChangedAt > 500UL)
    {
        pmLogging.LogLn("Frequency changed to " + String(currentFrequency) );
        previousFrequency = currentFrequency;

        if(TunerButtons.SavePresetButtonPressed)
            SaveCurrentChannel(_current_station_preset);

        clearRDS();
        _lastRDSUpdate = now;
    }

    if(!_seekSearching && _bands[_currentBand].bandType == FM_BAND_TYPE)
    {
        if(now - _lastRDSUpdate > 50)
        {
            checkRDS();
            _lastRDSUpdate = now;
        }
    }
}
