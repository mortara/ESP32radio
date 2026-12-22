// What the tuner tells about itself: displays, console, web page and Home
// Assistant. The tuner itself is in fmtuner4735.cpp.

#include "fmtuner4735.hpp"
#include "menu.hpp"
#include "tunerbuttons.hpp"
#include <radio_logic.h>

// ---------------------------------------------------------------------------
// Displays
// ---------------------------------------------------------------------------

String FMTuner4735::GetFreqDisplayText()
{
    if(!_active)
        return "No tuner!";

    if(isFm())
        return String((double)_receiver.Frequency() / 100.0, 2);

    return String(_receiver.Frequency());
}

String FMTuner4735::GetClockDisplayText()
{
    if(!_active)
        return "Tuner not found!";

    if(_displayPage == 1 || _seeker.Active())
        return _rds.Message();

    if(_displayPage > 1)
        return Menu.GetInfoPage(_displayPage - 2);

    // As wide as the display, it would scroll otherwise
    String text = GetFreqDisplayText() + "  RSSI: " + String(_receiver.GetSignal().rssi) + " ";
    return text.substring(0, 16);
}

// ---------------------------------------------------------------------------
// Console
// ---------------------------------------------------------------------------

void FMTuner4735::DisplayInfo()
{
    pmLogging.LogLn("Radio info:");

    if(!_active)
    {
        pmLogging.LogLn(" -- inactive --");
        return;
    }

    if(!playing())
    {
        pmLogging.LogLn(" -- not running --");
        return;
    }

    pmLogging.LogLn(receptionText());
    pmLogging.LogLn("Volume: " + String(_receiver.Volume()));
    pmLogging.LogLn(String("Preset save mode is: ") + (TunerButtons.SavePresetButtonPressed ? "on" : "off"));

    logRds();

    pmLogging.LogLn("Chip: " + _receiver.ChipInfo());

    pmLogging.LogLn("Presets for band " + String(_receiver.CurrentBand().name));
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        pmLogging.LogLn("Preset " + String(i) + ": " + String(_presets.frequencies[i]));
}

String FMTuner4735::receptionText() const
{
    const TunerReceiver::Signal &signal = _receiver.GetSignal();

    String text = "You are tuned on ";
    if(isFm())
    {
        text += String(_receiver.Frequency() / 100.0, 2) + "MHz ";
        text += signal.stereo ? "STEREO" : "MONO";
        text += " (Blend " + String(signal.blend) + "% Multipath " + String(signal.multipath) + "% Offset " + String(signal.offset) + "kHz)";
    }
    else
    {
        text += String(_receiver.Frequency()) + "kHz";
    }

    return text + " [SNR:" + String(signal.snr) + "dB Signal:" + String(signal.rssi) + "dBuV]";
}

void FMTuner4735::logRds() const
{
    if(_rds.Message().length() > 0)
        pmLogging.LogLn("RDS Msg: " + _rds.Message());

    if(_rds.StationName().length() > 0)
        pmLogging.LogLn("RDS Station: " + _rds.StationName());

    if(_rds.Time().length() > 0)
        pmLogging.LogLn("RDS Time: " + _rds.Time());

    if(_rds.ProgrammeId() != 0)
        pmLogging.LogLn("RDS PI: " + String(_rds.ProgrammeId(), HEX) + " PTY: " + String(_rds.ProgrammeType()) + " " + _rds.ProgrammeTypeName());
}

// ---------------------------------------------------------------------------
// Web page
// ---------------------------------------------------------------------------

void FMTuner4735::WebState(JsonObject out)
{
    out["type"] = "tuner";
    out["ok"] = _active;

    if(!_receiver.HasBand())
        return;

    const Band &band = _receiver.CurrentBand();
    const TunerReceiver::Signal &signal = _receiver.GetSignal();

    out["band"] = band.name;
    out["fm"] = band.IsFm();
    out["frequency"] = _receiver.Frequency();
    out["min"] = band.minimum;
    out["max"] = band.maximum;
    out["rssi"] = signal.rssi;
    out["snr"] = signal.snr;
    out["rds"] = _rds.Message();
    out["station"] = _rds.StationName();
    out["pty"] = _rds.ProgrammeTypeName();
    if(_rds.ProgrammeId() != 0)
    {
        char id[5];
        snprintf(id, sizeof(id), "%04X", _rds.ProgrammeId());
        out["pi"] = id;
    }
    out["rdsTime"] = _rds.Time();
    out["stereo"] = signal.stereo;
    out["blend"] = signal.blend;
    out["multipath"] = signal.multipath;
    out["offset"] = signal.offset;

    if(!band.IsFm())
        antennaState(out);

    out["chip"] = _receiver.ChipInfo();
    out["seek"] = _seeker.Direction();
    out["scan"] = _scanner.Running();
    out["volume"] = _receiver.Volume();
    out["volumeMax"] = TunerReceiver::VolumeMax;
    out["preset"] = _presets.last;

    JsonArray presets = out["presets"].to<JsonArray>();
    for(uint16_t frequency : _presets.frequencies)
        presets.add(frequency);
}

// AM: the tuning capacitor and, where the chip tunes the ferrite rod, the
// inductance of the rod that follows from it
void FMTuner4735::antennaState(JsonObject out) const
{
    uint16_t steps = _receiver.GetSignal().antennaCap;
    uint32_t capacitance = RadioLogic::AntennaCapacitance(steps);

    out["antcap"] = steps;
    out["antcapPf"] = (capacitance + 50) / 100 / 10.0f;
    out["antL"] = _receiver.CurrentBand().UsesFerriteRod() ? RadioLogic::ResonantInductance(_receiver.Frequency(), capacitance) : 0;
}

// ---------------------------------------------------------------------------
// Home Assistant
// ---------------------------------------------------------------------------

// Runs in the network task
bool FMTuner4735::setupMQTT()
{
    static const Mqtt::SensorInfo sensors[] = {
        {"Frequency", "frequency", "Hz", "mdi:sine-wave"},
        {"Band", "", "", "mdi:radio"},
        {"BandLowerLimit", "frequency", "Hz", "mdi:sine-wave"},
        {"BandHighLimit", "frequency", "Hz", "mdi:sine-wave"},
        {"RSSI", "signal_strength", "dB", "mdi:radio-tower"},
        {"SNR", "signal_strength", "dB", "mdi:radio-tower"},
        {"RDSMSG", "", "", "mdi:message-processing"},
        {"Station", "", "", "mdi:radio"},
        {"ProgramType", "", "", "mdi:tag"},
        {"Audio", "", "", "mdi:speaker-multiple"},
        {"Multipath", "", "%", "mdi:signal-variant"},
        {"BandData", "", "", "mdi:radio-tower"},
    };

    if(!Mqtt::AnnounceSensors("SI4735", sensors))
        return false;

    pmCommonLib.MQTTConnector.SetupButton("StartSeek", "SI4735", "", "mdi:radio-tower");
    pmCommonLib.MQTTConnector.SetupButton("StopSeek", "SI4735", "", "mdi:radio-tower");
    return true;
}

void FMTuner4735::sendMQTTState()
{
    const Band &band = _receiver.CurrentBand();
    const TunerReceiver::Signal &signal = _receiver.GetSignal();

    JsonDocument payload;
    payload["Frequency"] = _receiver.Frequency();
    payload["RSSI"] = signal.rssi;
    payload["SNR"] = signal.snr;
    payload["Band"] = band.name;
    payload["BandLowerLimit"] = band.minimum;
    payload["BandHighLimit"] = band.maximum;
    payload["Preset"] = _presets.last;
    payload["RDSMSG"] = _rds.Message();
    payload["Station"] = _rds.StationName();
    payload["ProgramType"] = _rds.ProgrammeTypeName();
    payload["Audio"] = band.IsFm() && signal.stereo ? "Stereo" : "Mono";
    payload["Multipath"] = signal.multipath;

    char details[160];
    snprintf(details, sizeof(details), "Smallstep %2.2d | Step %2.2d | Bw %2.2d | disableAgc %2.2d  | agcIdx %2.2d | agcNdx %2.2d | avcIdx %2.2d",
             band.smallStep, band.raster, band.bandwidth, band.disableAgc, band.agcIndex, band.agcIndex, band.avcMaxGain);
    payload["BandData"] = String(details);

    Mqtt::Publish(payload, "SI4735");
}
