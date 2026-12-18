#include "fmtuner4735.hpp"
#include "rotary_encoder.hpp"
#include "tunerbuttons.hpp"
#include <radio_logic.h>

FMTuner4735::FMTuner4735()
{
    pmLogging.LogLn("Start Si4735 ...");

    pinMode(Pins::SI4735_RESET, OUTPUT);
    digitalWrite(Pins::SI4735_RESET, HIGH);

    _radio = new SI4735();
    uint8_t adr = _radio->getDeviceI2CAddress(Pins::SI4735_RESET);
    if(adr == 0)
    {
        pmLogging.LogLn("Si4735 not found!" );
        return;
    }

    _radio->setTuneFrequencyAntennaCapacitor(0);
    _radio->setup(Pins::SI4735_RESET,0,FM_FUNCTION, SI473X_ANALOG_AUDIO, XOSCEN_CRYSTAL, 0);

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

    SignalIndicator.SetRange(0, 127);

    // Stop() powers the chip down, which loses all settings: apply the band again
    _running = true;
    applyBand(_requestedBand);
    _radio->setVolume(_volume);

    _lastRotaryCount = RotaryEncoder.GetCounter();

    DisplayInfo();

    return _current_station_preset;
}

void FMTuner4735::Stop()
{
    if(!_active || !_running)
        return;

    pmLogging.LogLn("FMTuner stop ...");

    _seekmode = Seek::Off;
    SavePresets();

    _radio->powerDown();
    _running = false;
}

// Configures the chip for a band and tunes to the last used preset of it
void FMTuner4735::applyBand(uint8_t bandIdx)
{
    if(!_active || bandIdx >= BandCount)
        return;

    _seekmode = Seek::Off;
    pmLogging.LogLn("Switch to band " + String(bandIdx));

    // Keep the presets of the band we are leaving
    if(bandValid() && _currentBand != bandIdx)
        SavePresets();

    const Band &b = _bands[bandIdx];

    if (b.bandType == FM_BAND_TYPE)
    {
        pmLogging.LogLn("... FM Mode band " + String(b.bandName));

        _radio->setFM(b.minimumFreq, b.maximumFreq, b.currentFreq, tabFmStep[b.currentStepIdx]);

        _radio->setFmSoftMuteMaxAttenuation(0);
        _radio->setFmStereoOn();
        _radio->setFMDeEmphasis(2);
        _radio->RdsInit();
        _radio->setRdsConfig(1, 0,0,0,0);
        _radio->setFifoCount(1);

        _smallstep = tabFmStep[0];
        _step = tabFmStep[1];
    }
    else
    {
        pmLogging.LogLn("... AM Mode band " + String(b.bandName));

        // set the tuning capacitor for SW or MW/LW
        _radio->setTuneFrequencyAntennaCapacitor((b.bandType == MW_BAND_TYPE || b.bandType == LW_BAND_TYPE) ? 0 : 1);

        _radio->setAM(b.minimumFreq, b.maximumFreq, b.currentFreq, tabAmStep[b.currentStepIdx]);

        _radio->setBandwidth(bandwidthAM[b.bandwidthIdx].idx, 1);
        _radio->setAmSoftMuteMaxAttenuation(b.softMuteMaxAttenuation); // Soft Mute for AM or SSB
        _radio->setAutomaticGainControl(b.disableAgc, b.agcNdx);

        _radio->setSeekAmLimits(b.minimumFreq, b.maximumFreq); // Consider the range all defined current band
        _radio->setSeekAmSpacing(5); // Max 10kHz for spacing
        _radio->setAvcAmMaxGain(b.avcIdx);

        _smallstep = tabAmStep[0];
        _step = tabAmStep[1];
    }

    _currentBand = (int8_t)bandIdx;

    FrequencyIndicator.SetRange(b.minimumFreq, b.maximumFreq);

    LoadPresets();

    SwitchPreset(_current_station_preset);

    // Tuning to the preset is not a manual frequency change
    previousFrequency = currentFrequency;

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

    _seekmode = Seek::Off;
    setFrequency(frequency);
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
    out["seek"] = _seekmode == Seek::Off ? 0 : (_seekmode == Seek::Up ? 1 : -1);
    out["volume"] = _volume;
    out["volumeMax"] = 63;
    out["preset"] = _current_station_preset;

    JsonArray presets = out["presets"].to<JsonArray>();
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        presets.add(_station_presets[i]);
}

void FMTuner4735::step(int32_t delta)
{
    _seekmode = Seek::Off;
    setFrequency((int32_t)currentFrequency + delta);
}

void FMTuner4735::startSeek(Seek direction)
{
    pmLogging.LogLn(direction == Seek::Up ? "Start seek up" : "Start seek down");

    _seekmode = direction;
    _seekHolding = false;
    _seekStepTimer = millis();

    setFrequency((int32_t)currentFrequency + (direction == Seek::Up ? _smallstep : -(int32_t)_smallstep));
}

// Seek works as a scan: step through the band until a station is strong
// enough, stay there for a while, then go on. "Stop seek" keeps the station.
void FMTuner4735::seekLoop(unsigned long now)
{
    if(_seekmode == Seek::Off || now - _seekStepTimer < SeekStepMs)
        return;

    _seekStepTimer = now;

    readSignal();

    if(_rssi >= SeekRssiThreshold)
    {
        if(!_seekHolding)
        {
            _seekHolding = true;
            _seekHoldSince = now;
            pmLogging.LogLn("Seek: station at " + String(currentFrequency) + " RSSI: " + String(_rssi) + " SNR: " + String(_snr));
        }

        if(now - _seekHoldSince < SeekHoldMs)
            return;
    }

    _seekHolding = false;
    setFrequency((int32_t)currentFrequency + (_seekmode == Seek::Up ? _smallstep : -(int32_t)_smallstep));
}

void FMTuner4735::readSignal()
{
    _radio->getCurrentReceivedSignalQuality();
    _rssi = _radio->getCurrentRSSI();
    _snr = _radio->getCurrentSNR();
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
        line += _radio->getCurrentPilot() ? "STEREO" : "MONO";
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
    _seekmode = Seek::Off;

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

    SavePresets();
}

void FMTuner4735::LoadPresets()
{
    if(!bandValid())
        return;

    pmLogging.LogLn("Load presets for band " + String(_currentBand));

    const Band &b = _bands[_currentBand];

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        _station_presets[i] = 0;
    _station_presets[0] = b.currentFreq;
    _current_station_preset = 0;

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
        _station_presets[i] = _prefs.getUShort(key.c_str(), _station_presets[i]);
    }

    uint16_t last = _prefs.getUShort("LASTPRESET", 0);
    _current_station_preset = last < Config::PRESET_COUNT ? (uint8_t)last : 0;

    _prefs.end();
}

void FMTuner4735::SavePresets()
{
    if(!bandValid())
        return;

    pmLogging.LogLn("Save presets band " + String(_currentBand));

    const Band &b = _bands[_currentBand];

    Preferences _prefs;
    String prefname = "radio_tuner_" + String(b.bandName);
    if(!_prefs.begin(prefname.c_str(), false))
    {
        pmLogging.LogLn("Could not open preset file " + prefname);
        return;
    }

    // Only changed values are written, to spare the flash
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String key = "PRESET_" + String(i);
        if(!_prefs.isKey(key.c_str()) || _prefs.getUShort(key.c_str(), 0) != _station_presets[i])
            _prefs.putUShort(key.c_str(), _station_presets[i]);
    }

    if(!_prefs.isKey("LASTPRESET") || _prefs.getUShort("LASTPRESET", 0) != _current_station_preset)
        _prefs.putUShort("LASTPRESET", _current_station_preset);

    _prefs.end();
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
            _seekmode = Seek::Off;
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

    if(now - _lastSignalUpdate > 1000UL)
    {
        readSignal();
        SignalIndicator.SetValue(_rssi);
        _lastSignalUpdate = now;
    }

    seekLoop(now);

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
            step((int32_t)_smallstep * steps);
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

    if(_bands[_currentBand].bandType == FM_BAND_TYPE)
    {
        if(now - _lastRDSUpdate > 50)
        {
            checkRDS();
            _lastRDSUpdate = now;
        }
    }
}
