// What the web pages show of the radio and do with it. The rest of the class is
// in radio.cpp, the web server side in webui.cpp.

#include "radio.hpp"
#include "pins.h"
#include "power_sensor.hpp"
#include "temperature_sensor.hpp"
#include "uptime_formatter.h"
#include "webui.hpp"

namespace
{
    const unsigned long WebStateIntervalMs = 250UL;

    // The list of the internet stations, all others are bands of the tuner
    const char *const InternetList = "inet";

    // A frequency sent by the page, 0 if it is not one
    uint16_t parseFrequency(const String &text)
    {
        long frequency = text.toInt();
        return frequency > 0 && frequency <= UINT16_MAX ? (uint16_t)frequency : 0;
    }

    // The input buttons LW .. FM are the bands 0 .. 5
    Command bandCommand(int band)
    {
        return InputCommand((uint8_t)(band + 1));
    }
}

// ---------------------------------------------------------------------------
// What the pages show
// ---------------------------------------------------------------------------

void Radio::updateWeb(unsigned long now)
{
    // Only while a browser is watching
    if(WebUi::Wanted() && now - _lastWebState > WebStateIntervalMs)
    {
        _lastWebState = now;
        WebUi::Publish(buildWebState());
    }

    // The preset lists only change when somebody saves a station, so they are
    // published on change instead of on a timer.
    uint32_t version = _inetRadio->PresetsVersion() + _fmtuner->PresetsVersion();
    if(!_stationsPublished || version != _stationsVersion)
    {
        _stationsPublished = true;
        _stationsVersion = version;
        publishStations();
    }
}

void Radio::publishStations()
{
    JsonDocument doc;

    _inetRadio->StationsJson(doc["inet"].to<JsonArray>());
    _fmtuner->StationsJson(doc["bands"].to<JsonArray>());
    _fmtuner->Scanner().Json(doc["scan"].to<JsonObject>());

    String json;
    serializeJson(doc, json);
    WebUi::PublishStations(std::move(json));
}

String Radio::buildWebState()
{
    JsonDocument doc;

    doc["device"] = Config::DEVICE_NAME;
    doc["model"] = Config::MODEL;
    doc["theme"] = WebUi::Theme();
    doc["input"] = (int)_currentInput.load();
    doc["preset"] = _currentPreset + 1;
    doc["hasPresets"] = hasPresets();
    doc["freq"] = _frequencyDisplayText;
    doc["line1"] = _clockDisplayText0;
    doc["line2"] = _clockDisplayText1;
    doc["time"] = _clock->GetDateTimeString();
    doc["uptime"] = uptime_formatter::getUptime();
    doc["loop"] = LoopTime;
    doc["psave"] = _powerSaveLevel;
    doc["fan"] = _fan.IsRunning();
    doc["spk"] = _spk->IsOn();

    JsonObject sys = doc["sys"].to<JsonObject>();
    sys["heap"] = esp_get_free_heap_size();
    sys["psram"] = ESP.getFreePsram();
    sys["sketch"] = ESP.getFreeSketchSpace();
    sys["chip"] = ESP.getChipModel();
    sys["cores"] = ESP.getChipCores();
    sys["mhz"] = ESP.getCpuFreqMHz();
    sys["flash"] = ESP.getFlashChipSize();
    // Why the device started: 1 power on, 3 software restart, 4 crash,
    // 5/6/7 watchdog, 9 brownout (esp_reset_reason_t)
    sys["reset"] = (int)esp_reset_reason();

    JsonObject net = doc["net"].to<JsonObject>();
    net["ssid"] = WiFi.SSID();
    net["rssi"] = WiFi.RSSI();
    net["ip"] = WiFi.localIP().toString();
    net["mqtt"] = Mqtt::Active();

    TemperatureSensor1.WebState(doc["env"].to<JsonObject>());
    PowerSensor.WebState(doc["pwr"].to<JsonObject>());

    JsonObject player = doc["player"].to<JsonObject>();
    if(_player != nullptr)
        _player->WebState(player);
    else
        player["type"] = "none";

    String json;
    serializeJson(doc, json);
    return json;
}

// ---------------------------------------------------------------------------
// What the pages do
// ---------------------------------------------------------------------------

void Radio::HandleWebAction(const String &action, const String &value)
{
    pmLogging.LogLn("Web: " + action + " " + value);

    if(!operational())
        return;

    if(action == "theme")
    {
        if(!WebUi::SetTheme(value))
            pmLogging.LogLn("Unknown design: " + value);
    }
    else if(action == "country")
    {
        _inetRadio->SetSeekCountry(value);
    }
    else if(action == "category")
    {
        _inetRadio->SetSeekCategory(value);
    }
    else if(action == "station")
    {
        if(_player == _inetRadio)
            _inetRadio->SetStation(value);
    }
    else if(action == "tune")
    {
        if(_player == _fmtuner)
            _fmtuner->TuneTo(parseFrequency(value));
    }
}

// list: "inet" or the name of a tuner band. json: an array with one entry per
// preset button, {"name":..,"url":..} for internet radio, a frequency for the
// tuner. The list is taken over completely or not at all.
void Radio::SaveStations(const String &list, const String &json)
{
    if(!operational())
        return;

    JsonDocument doc;
    bool ok = !deserializeJson(doc, json) && doc.is<JsonArray>() && doc.size() == Config::PRESET_COUNT;

    if(ok)
        ok = list == InternetList ? saveInternetStations(doc.as<JsonArrayConst>()) : saveTunerStations(list, doc.as<JsonArrayConst>());

    pmLogging.LogLn(String(ok ? "Stations saved: " : "Stations rejected: ") + list);

    if(ok && _player != nullptr)
    {
        _currentPreset = _player->CurrentPreset();
        updatePresetLed();
    }
}

bool Radio::saveInternetStations(JsonArrayConst list)
{
    Station stations[Config::PRESET_COUNT];
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        stations[i].name = list[i]["name"] | "";
        stations[i].url = list[i]["url"] | "";
    }

    return _inetRadio->SetPresets(stations);
}

bool Radio::saveTunerStations(const String &band, JsonArrayConst list)
{
    uint16_t frequencies[Config::PRESET_COUNT];
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        // Anything but a whole number in range is refused, not rounded
        if(!list[i].is<uint16_t>())
            return false;

        frequencies[i] = list[i].as<uint16_t>();
    }

    return _fmtuner->SetBandPresets(band, frequencies);
}

// Plays a station of the stations page without storing it. value is the
// stream address (list "inet") or the frequency in the unit of the band.
void Radio::PlayStation(const String &list, const String &name, const String &value)
{
    if(!operational())
        return;

    pmLogging.LogLn("Web: play " + list + " " + value);

    if(list == InternetList)
    {
        Station station = {name, value};
        if(!station.Valid())
            return;

        ExecuteCommand(Command::InputInternet);
        _inetRadio->PlayUrl(station);
        return;
    }

    int band = TunerBands::IndexOf(list);
    uint16_t frequency = parseFrequency(value);
    if(band < 0 || frequency == 0)
        return;

    ExecuteCommand(bandCommand(band));
    _fmtuner->TuneTo(frequency);
}

void Radio::ScanBand(const String &list)
{
    if(!operational())
        return;

    pmLogging.LogLn("Web: scan " + list);

    if(list.length() == 0)
    {
        // finishBandScan() switches back to what was playing
        _fmtuner->CancelScan();
        return;
    }

    int band = TunerBands::IndexOf(list);
    if(band < 0 || _fmtuner->Scanner().Running())
        return;

    Input before = _currentInput;
    ExecuteCommand(bandCommand(band));

    if(_fmtuner->StartScan())
    {
        _scanActive = true;
        _scanReturnInput = before;
    }
    else
    {
        switchInput(before);
    }
}
