#include "internetradio.hpp"
#include "dacindicator.hpp"
#include "rotary_encoder.hpp"
#include "taskqueue.hpp"
#include "tunerbuttons.hpp"
#include "vs1053.hpp"
#include <algorithm>

namespace
{
    const char *const PrefsName = "internetradio";
    const char *const KeyLastPreset = "LASTPRESET";
    const char *const KeyVolume = "VOLUME";

    String nameKey(uint8_t preset)
    {
        return "STATIONNAME_" + String(preset);
    }

    String urlKey(uint8_t preset)
    {
        return "STATIONURL_" + String(preset);
    }

    void putIfChanged(Preferences &prefs, const String &key, const String &value)
    {
        if(prefs.getString(key.c_str(), "") != value)
            prefs.putString(key.c_str(), value);
    }

    std::vector<String> namesOf(const std::vector<Station> &stations)
    {
        std::vector<String> names;
        for(const Station &station : stations)
            names.push_back(station.name);
        return names;
    }

    // Network task
    void announceSelect(const char *name, const std::vector<String> &options)
    {
        pmCommonLib.MQTTConnector.SetupSelect(name, "Internetradio", "", "mdi:radio", options);
    }
}

InternetRadio::InternetRadio()
{
    pmLogging.LogLn("InternetRadio setup ...");

    loadPresets();

    unsigned long now = millis();
    _signalTimer.Restart(now);
    _mqttTimer.Restart(now);
    _displayPageSince = now;

    _stream.Begin();
}

// ---------------------------------------------------------------------------
// Start, stop, presets
// ---------------------------------------------------------------------------

uint8_t InternetRadio::Start()
{
    pmLogging.LogLn("InternetRadio start ...");

    _running = true;
    // WiFi level in dBm, from barely usable to very good
    SignalIndicator.SetRange(-90, -40);
    MP3Player.Begin();

    _lastRotaryCount = RotaryEncoder.GetCounter();
    showDisplayPage(0, millis());

    play(_presets[_currentPreset]);

    return _currentPreset;
}

void InternetRadio::Stop()
{
    if(!_running)
        return;

    pmLogging.LogLn("InternetRadio stop ...");

    _running = false;
    _stream.Stop();
    _search.CancelPending();

    MP3Player.End();
    SignalIndicator.Rest();

    savePresets();
}

void InternetRadio::play(const Station &station)
{
    pmLogging.LogLn("Playing " + station.name + " (" + station.url + ")");

    _playing = station;
    _streamTitle = "";
    _stream.Play(station.url);
}

void InternetRadio::PlayUrl(const Station &station)
{
    Station trimmed = station.Trimmed();

    if(!_running || !trimmed.Valid())
        return;

    _search.CancelSelection();
    play(trimmed);
    updateMqtt();
}

void InternetRadio::SwitchPreset(uint8_t num)
{
    if(num >= Config::PRESET_COUNT)
        return;

    pmLogging.LogLn("InternetRadio::SwitchPreset to " + String(num));
    _currentPreset = num;

    // During station search the preset buttons only choose the slot that
    // "save preset" writes to.
    if(_search.On())
    {
        if(TunerButtons.SavePresetButtonPressed && _playing.url.length() > 0)
            saveAsPreset(num);
        return;
    }

    play(_presets[num]);
    updateMqtt();
}

// Stores the station that is playing
void InternetRadio::saveAsPreset(uint8_t preset)
{
    pmLogging.LogLn("Saving " + _playing.name + " as preset " + String(preset + 1));
    _presets[preset] = _playing;
    _presetsVersion++;
    savePresets();
}

bool InternetRadio::SetPresets(const Station list[Config::PRESET_COUNT])
{
    Station cleaned[Config::PRESET_COUNT];

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        cleaned[i] = list[i].Trimmed();
        if(!cleaned[i].Valid())
            return false;
    }

    // Is the station of the current preset button what is playing right now?
    bool onPreset = _running && !_search.On() && _playing.url == _presets[_currentPreset].url;

    std::copy(std::begin(cleaned), std::end(cleaned), _presets);
    _presetsVersion++;

    if(onPreset)
    {
        followPlayingStation();

        // Possibly renamed
        _playing.name = _presets[_currentPreset].name;
    }

    savePresets();

    if(onPreset)
        updateMqtt();

    return true;
}

// The presets have changed while the current one was playing
void InternetRadio::followPlayingStation()
{
    if(_presets[_currentPreset].url == _playing.url)
        return;

    // The playing station may only have moved to another button
    const Station *end = std::end(_presets);
    const Station *moved = std::find_if(std::cbegin(_presets), std::cend(_presets), [this](const Station &station) { return station.url == _playing.url; });

    if(moved != end)
        _currentPreset = (uint8_t)(moved - _presets);
    else
        play(_presets[_currentPreset]);     // The button got a new address: follow it
}

void InternetRadio::StationsJson(JsonArray out)
{
    for(const Station &preset : _presets)
    {
        JsonObject station = out.add<JsonObject>();
        station["name"] = preset.name;
        station["url"] = preset.url;
    }
}

void InternetRadio::loadPresets()
{
    pmLogging.LogLn("Loading internetradio presets");

    Preferences prefs;
    if(!prefs.begin(PrefsName, false))
    {
        pmLogging.LogLn("unable to open preferences");
        return;
    }

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String name = prefs.getString(nameKey(i).c_str(), "");
        String url = prefs.getString(urlKey(i).c_str(), "");

        // Slots that were never saved keep the built-in station
        if(name != "" && url.startsWith("http"))
            _presets[i] = {name, url};
    }

    uint16_t last = prefs.getUShort(KeyLastPreset, 0);
    _currentPreset = last < Config::PRESET_COUNT ? (uint8_t)last : 0;

    MP3Player.SetVolume(prefs.getUChar(KeyVolume, MP3Player.GetVolume()));
}

// Only changed values are written, to spare the flash
void InternetRadio::savePresets()
{
    pmLogging.LogLn("Saving internetradio");

    Preferences prefs;
    if(!prefs.begin(PrefsName, false))
    {
        pmLogging.LogLn("Could not open preferences " + String(PrefsName));
        return;
    }

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        putIfChanged(prefs, nameKey(i), _presets[i].name);
        putIfChanged(prefs, urlKey(i), _presets[i].url);
    }

    if(prefs.getUShort(KeyLastPreset, 0xFFFF) != _currentPreset)
        prefs.putUShort(KeyLastPreset, _currentPreset);

    if(_volumeDirty || !prefs.isKey(KeyVolume))
    {
        prefs.putUChar(KeyVolume, MP3Player.GetVolume());
        _volumeDirty = false;
    }
}

// ---------------------------------------------------------------------------
// Commands and main loop
// ---------------------------------------------------------------------------

void InternetRadio::HandleCommand(Command cmd)
{
    if(!_running)
        return;

    switch(cmd)
    {
        case Command::VolumeUp:
            changeVolume(4);
            break;
        case Command::VolumeDown:
            changeVolume(-4);
            break;
        case Command::Beep:
            MP3Player.Beep();
            break;
        case Command::StepUp:
            _search.StepCategory(1);
            break;
        case Command::StepDown:
            _search.StepCategory(-1);
            break;
        case Command::BigStepUp:
            _search.StepCountry(1);
            break;
        case Command::BigStepDown:
            _search.StepCountry(-1);
            break;
        case Command::SeekUp:
            _search.Next();
            break;
        case Command::SeekDown:
            _search.Previous();
            break;
        case Command::SeekStop:
            if(_search.On())
                _search.Leave();
            else
                _search.Enter();
            break;
        default:
            break;
    }
}

void InternetRadio::changeVolume(int steps)
{
    MP3Player.ChangeVolume(steps);
    _volumeDirty = true;
    _volumeShown.Schedule(millis(), VolumeShownMs);
}

void InternetRadio::Loop()
{
    if(!_running)
        return;

    unsigned long now = millis();

    updateTitle(now);
    turnDisplayPage(now);

    if(_mqttTimer.Due(now))
    {
        announceEntities();
        updateMqtt();
    }

    if(_signalTimer.Due(now))
        updateSignalMeter();

    if(_dialTimer.Due(now))
        pollDial();

    _volumeShown.Take(now);

    _search.Loop(now);
    if(_search.TakeSelection(now))
        playSelection();
}

// Picks up a new title of the stream
void InternetRadio::updateTitle(unsigned long now)
{
    String title;
    if(!_stream.TakeTitle(title) || title == _streamTitle)
        return;

    _streamTitle = title;
    _streamTitle.trim();
    pmLogging.LogLn("Now playing: " + _streamTitle);

    showDisplayPage(0, now);
    updateMqtt();
}

void InternetRadio::showDisplayPage(uint8_t page, unsigned long now)
{
    _displayPage = page;
    _displayPageSince = now;
}

// The title page stays longer than the WiFi info pages
void InternetRadio::turnDisplayPage(unsigned long now)
{
    if(now - _displayPageSince > (_displayPage == 0 ? TitlePageMs : InfoPageMs))
        showDisplayPage((_displayPage + 1) % DisplayPages, now);
}

void InternetRadio::updateSignalMeter()
{
    // RSSI() is 0 without a connection
    if(WiFi.isConnected())
        SignalIndicator.SetValue(WiFi.RSSI());
    else
        SignalIndicator.Rest();
}

// The dial sets the volume
void InternetRadio::pollDial()
{
    int64_t count = RotaryEncoder.GetCounter();
    if(count == _lastRotaryCount)
        return;

    changeVolume((int)(count - _lastRotaryCount) * 2);
    _lastRotaryCount = count;
}

// Plays the station chosen in the search
void InternetRadio::playSelection()
{
    play(*_search.Selected());

    if(TunerButtons.SavePresetButtonPressed)
        saveAsPreset(_currentPreset);

    updateMqtt();
}

// ---------------------------------------------------------------------------
// Displays, console, web page
// ---------------------------------------------------------------------------

String InternetRadio::statusText() const
{
    switch(_stream.GetState())
    {
        case StreamPlayer::State::Playing:
            return _playing.name;
        case StreamPlayer::State::Failed:
            return "No stream";
        default:
            return WiFi.status() == WL_CONNECTED ? "Connecting" : "No WIFI";
    }
}

const char *InternetRadio::stateName() const
{
    switch(_stream.GetState())
    {
        case StreamPlayer::State::Playing:
            return "playing";
        case StreamPlayer::State::Connecting:
            return "connecting";
        case StreamPlayer::State::Failed:
            return "failed";
        default:
            return "idle";
    }
}

// The chip counts the attenuation: 0 is the loudest
int InternetRadio::volumePercent()
{
    return 100 - (int)MP3Player.GetVolume();
}

String InternetRadio::GetFreqDisplayText()
{
    if(!_search.On())
        return statusText();

    if(const Station *station = _search.Selected())
        return station->name;

    return _search.Loading() ? "Loading" : "No stations";
}

String InternetRadio::GetClockDisplayText()
{
    if(_volumeShown.Pending())
        return "Volume: " + String(volumePercent()) + "%";

    if(_search.On())
        return _search.DisplayText();

    switch(_displayPage)
    {
        case 1:
            return WiFi.SSID();
        case 2:
            return WiFi.localIP().toString();
        case 3:
            return " RSSI: " + String(WiFi.RSSI()) + " dB";
        default:
            // "Artist - Song", if the station sends it
            return _streamTitle.length() > 0 && _stream.Playing() ? _streamTitle : statusText();
    }
}

void InternetRadio::DisplayInfo()
{
    pmLogging.LogLn("Internetradio:");
    pmLogging.LogLn("Current stream: " + _playing.name + " (" + _playing.url + ")");
    pmLogging.LogLn("Status: " + statusText());
    if(_streamTitle.length() > 0)
        pmLogging.LogLn("Title: " + _streamTitle);
    pmLogging.LogLn("Played " + String(_stream.BytesPlayed()) + " bytes");

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        pmLogging.LogLn("Preset " + String(i + 1) + ": " + _presets[i].name + " (" + _presets[i].url + ")");
}

void InternetRadio::WebState(JsonObject out)
{
    out["type"] = "inet";
    out["state"] = stateName();
    out["station"] = _playing.name;
    out["url"] = _playing.url;
    out["title"] = _streamTitle;
    out["bytes"] = _stream.BytesPlayed();
    out["volume"] = volumePercent();
    out["volumeMax"] = 100;
    out["preset"] = _currentPreset;

    JsonArray presets = out["presets"].to<JsonArray>();
    for(const Station &preset : _presets)
        presets.add(preset.name);

    _search.WebState(out["search"].to<JsonObject>());
}

// ---------------------------------------------------------------------------
// Home Assistant
// ---------------------------------------------------------------------------

void InternetRadio::announceEntities()
{
    // Copies, because the setup runs in the network task
    std::vector<String> names = namesOf(_search.Stations());
    std::vector<String> countries = _search.Countries();
    std::vector<String> categories = _search.Categories();

    _mqtt.Ensure([names, countries, categories]() {
        static const Mqtt::SensorInfo sensors[] = {
            {"Station", "", "", "mdi:radio"},
            {"Title", "", "", "mdi:music"},
            {"BytesPlayed", "data_size", "B", "mdi:radio"},
            {"URL", "", "", ""},
        };

        if(!Mqtt::AnnounceSensors("Internetradio", sensors))
            return false;

        announceSelect("Country", countries);
        announceSelect("Category", categories);
        if(!names.empty())
            announceSelect("SeekStation", names);

        return true;
    });
}

void InternetRadio::onNewStationList()
{
    std::vector<String> names = namesOf(_search.Stations());

    if(!names.empty() && _mqtt.Ready())
    {
        NetQueue.Post([names]() {
            if(pmCommonLib.MQTTConnector.isActive())
                announceSelect("SeekStation", names);
        });
    }

    updateMqtt();
}

void InternetRadio::updateMqtt()
{
    if(!_mqtt.Ready())
        return;

    bool playing = _stream.Playing();

    JsonDocument state;
    state["Station"] = playing ? _playing.name : String("Not connected");
    state["URL"] = playing ? _playing.url : String("-");
    state["Title"] = playing ? _streamTitle : String("");
    state["BytesPlayed"] = String(playing ? _stream.BytesPlayed() : 0);
    Mqtt::Publish(state, "Internetradio");

    const Station *selected = _search.Selected();

    JsonDocument search;
    search["Country"] = _search.Country();
    search["Category"] = _search.Category();
    search["SeekStation"] = selected != nullptr ? selected->name : String("No stations");
    Mqtt::Publish(search, "Internetradio", false, SELECT);
}
