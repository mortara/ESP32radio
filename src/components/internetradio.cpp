#include "internetradio.hpp"
#include "rotary_encoder.hpp"
#include "tunerbuttons.hpp"

namespace
{
    const char *PrefsName = "internetradio";
    const char *UserAgent = "ESP32Radio/1.0";

    // Plain HTTP on purpose: saves the memory and time of a TLS handshake for
    // a public station directory. HTTP/1.0 makes the server answer unchunked,
    // so the JSON can be parsed straight from the socket.
    const char *StationSearchUrl = "http://de1.api.radio-browser.info/json/stations/search";

    class Lock
    {
        SemaphoreHandle_t _handle;
    public:
        explicit Lock(SemaphoreHandle_t handle) : _handle(handle) { xSemaphoreTake(_handle, portMAX_DELAY); }
        ~Lock() { xSemaphoreGive(_handle); }
    };
}

InternetRadio::InternetRadio()
{
    pmLogging.LogLn("InternetRadio setup ...");

    _shared = xSemaphoreCreateMutex();
    _stationNames = std::make_shared<std::vector<String>>();

    LoadPresets();

    _signaltimer = clockdisplaypagetimer = _mqtttimer = millis();

    // Own task on the other core than the main loop: the decoder must never run
    // dry because a display update or an I2C device is slow, and connecting to
    // an https stream must not freeze the front panel.
    xTaskCreatePinnedToCore(audioTaskEntry, "Audio", 16384, this, 2, &_audioTask, 0);
}

// ---------------------------------------------------------------------------
// Audio task
// ---------------------------------------------------------------------------

void InternetRadio::audioTaskEntry(void *self)
{
    static_cast<InternetRadio *>(self)->audioTask();
}

// The logging library is not thread safe, so the main loop does the logging
void InternetRadio::logFromAudioTask(const String &text)
{
    UiQueue.Post([text]() { pmLogging.LogLn(text); });
}

void InternetRadio::audioTask()
{
    uint32_t serial = 0;
    String url;
    bool open = false;
    unsigned long retryAt = millis();

    for(;;)
    {
        if(!_wantPlay)
        {
            if(open)
            {
                closeStream();
                open = false;
            }
            _streamState = StreamState::Idle;
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        uint32_t requested = _requestSerial;
        if(requested != serial)
        {
            if(open)
            {
                closeStream();
                open = false;
            }

            {
                Lock lock(_shared);
                url = _requestUrl;
            }
            serial = requested;
            retryAt = millis();
        }

        if(!open)
        {
            if(WiFi.status() != WL_CONNECTED || (int32_t)(millis() - retryAt) < 0)
            {
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }

            _streamState = StreamState::Connecting;
            open = openStream(url);

            if(!open)
            {
                _streamState = StreamState::Failed;
                retryAt = millis() + ReconnectDelayMs;
                continue;
            }

            _streamState = StreamState::Playing;
        }

        if(!pumpStream())
        {
            closeStream();
            open = false;
            _streamState = StreamState::Connecting;
            retryAt = millis() + ReconnectDelayMs;
            logFromAudioTask("Stream lost, reconnecting ...");
        }

        // Publish a new title together with the request it belongs to
        if(_icy.TakeTitleChanged() && serial == _requestSerial)
        {
            {
                Lock lock(_shared);
                strlcpy(_sharedTitle, _icy.Title(), sizeof(_sharedTitle));
            }
            _titleSerial++;
        }
    }
}

bool InternetRadio::openStream(const String &requestUrl)
{
    static const char *headerKeys[] = {"icy-metaint", "Location"};

    String url = requestUrl;

    // Redirects are followed by hand, because they may switch between http and https
    for(int hop = 0; hop < 5; hop++)
    {
        WiFiClient *client = &_plainClient;

        if(url.startsWith("https://"))
        {
            if(_secureClient == nullptr)
            {
                _secureClient = new WiFiClientSecure();
                // Radio streams are public; the certificate is not verified
                _secureClient->setInsecure();
            }
            client = _secureClient;
        }

        _http.setReuse(false);
        _http.useHTTP10(true);
        _http.setConnectTimeout(5000);
        _http.setTimeout(5000);
        _http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
        _http.setUserAgent(UserAgent);

        if(!_http.begin(*client, url))
        {
            logFromAudioTask("Invalid stream url: " + url);
            return false;
        }

        // Ask the server to embed the current title into the stream
        _http.addHeader("Icy-MetaData", "1");
        _http.collectHeaders(headerKeys, 2);

        int code = _http.GET();

        if(code == HTTP_CODE_OK)
        {
            _stream = _http.getStreamPtr();
            if(_stream == nullptr)
            {
                _http.end();
                return false;
            }

            _icy.Reset(_http.header("icy-metaint").toInt());
            _bufferLen = _bufferPos = 0;
            _lastData = millis();

            logFromAudioTask("Stream started: " + url);
            return true;
        }

        if(code == 301 || code == 302 || code == 303 || code == 307 || code == 308)
        {
            String location = _http.header("Location");
            _http.end();

            if(location.length() == 0)
                return false;

            if(location.startsWith("/"))
            {
                // Relative to the current host
                int hostEnd = url.indexOf('/', url.indexOf("://") + 3);
                location = (hostEnd < 0 ? url : url.substring(0, hostEnd)) + location;
            }

            url = location;
            continue;
        }

        logFromAudioTask("Stream " + url + " failed: " + (code < 0 ? HTTPClient::errorToString(code) : String(code)));
        _http.end();
        return false;
    }

    logFromAudioTask("Too many redirects: " + requestUrl);
    return false;
}

void InternetRadio::closeStream()
{
    _http.end();
    _stream = nullptr;
    _bufferLen = _bufferPos = 0;
}

// Moves data from the network to the decoder. Returns false when the stream
// has ended or stalled and should be opened again.
bool InternetRadio::pumpStream()
{
    if(_stream == nullptr)
        return false;

    if(_bufferPos >= _bufferLen)
    {
        int available = _stream->available();

        if(available > 0)
        {
            if(available > (int)StreamBufferSize)
                available = StreamBufferSize;

            int n = _stream->read(_buffer, available);
            if(n > 0)
            {
                _lastData = millis();

                // Takes the metadata out, in place
                _bufferLen = _icy.Feed(_buffer, (size_t)n, _buffer);
                _bufferPos = 0;
            }
        }
        else
        {
            if(!_stream->connected() || millis() - _lastData > NoDataTimeoutMs)
                return false;

            vTaskDelay(pdMS_TO_TICKS(5));
            return true;
        }
    }

    while(_bufferPos < _bufferLen)
    {
        size_t n = _bufferLen - _bufferPos;
        if(n > MP3buffersize)
            n = MP3buffersize;

        // The decoder's buffer is full: try again in a moment
        if(!MP3Player.PlayData(&_buffer[_bufferPos], (uint8_t)n))
            break;

        _bufferPos += n;
        _bytesPlayed += n;
    }

    // A decoder that takes no data at all for a long time is stuck as well
    if(_bufferPos < _bufferLen && millis() - _lastData > 3 * NoDataTimeoutMs)
        return false;

    vTaskDelay(1);
    return true;
}

// ---------------------------------------------------------------------------
// Main loop side
// ---------------------------------------------------------------------------

void InternetRadio::play(const Station &station)
{
    pmLogging.LogLn("Playing " + station.name + " (" + station.url + ")");

    _playing = station;
    _streamTitle = "";
    _bytesPlayed = 0;

    {
        Lock lock(_shared);
        _requestUrl = station.url;
        _sharedTitle[0] = '\0';
    }

    _requestSerial++;
    _wantPlay = true;
}

uint8_t InternetRadio::Start()
{
    pmLogging.LogLn("InternetRadio start ...");

    _running = true;
    // WiFi level in dBm, from barely usable to very good
    SignalIndicator.SetRange(-90, -40);
    MP3Player.Begin();

    _lastRotaryCount = RotaryEncoder.GetCounter();
    clockdisplaypage = 0;
    clockdisplaypagetimer = millis();

    play(_presets[_current_station_preset]);

    return _current_station_preset;
}

void InternetRadio::Stop()
{
    if(!_running)
        return;

    pmLogging.LogLn("InternetRadio stop ...");

    _running = false;
    _wantPlay = false;
    _stationSwitchPending = false;
    _listRequestPending = false;

    MP3Player.End();
    SignalIndicator.Rest();

    SavePresets();
}

void InternetRadio::DisplayInfo()
{
    pmLogging.LogLn("Internetradio:");
    pmLogging.LogLn("Current stream: " + _playing.name + " (" + _playing.url + ")");
    pmLogging.LogLn("Status: " + statusText());
    if(_streamTitle.length() > 0)
        pmLogging.LogLn("Title: " + _streamTitle);
    pmLogging.LogLn("Played " + String(_bytesPlayed.load()) + " bytes");

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        pmLogging.LogLn("Preset " + String(i + 1) + ": " + _presets[i].name + " (" + _presets[i].url + ")");
}

String InternetRadio::statusText()
{
    switch(_streamState.load())
    {
        case StreamState::Playing:
            return _playing.name;
        case StreamState::Failed:
            return "No stream";
        default:
            break;
    }

    if(WiFi.status() != WL_CONNECTED)
        return "No WIFI";

    return "Connecting";
}

String InternetRadio::GetFreqDisplayText()
{
    if(_seekmode)
    {
        if(haveSeekStation())
            return _stations[_seekIndex].name;

        return (_listLoading || _listRequestPending) ? "Loading" : "No stations";
    }

    return statusText();
}

String InternetRadio::GetClockDisplayText()
{
    if((int32_t)(millis() - _volumeShownUntil) < 0)
        return "Volume: " + String(100 - (int)MP3Player.GetVolume()) + "%";

    if(_seekmode)
    {
        String filter = countries[_seekCountry] + "-" + categories[_seekCategory];

        if(_listLoading || _listRequestPending)
            return filter + " ...";

        if(haveSeekStation())
            return String(_seekPage * StationsPerPage + _seekIndex + 1) + " " + _stations[_seekIndex].name;

        return filter + ": none";
    }

    switch(clockdisplaypage)
    {
        case 0:
            // "Artist - Song", if the station sends it
            if(_streamTitle.length() > 0 && _streamState.load() == StreamState::Playing)
                return _streamTitle;
            return statusText();
        case 1:
            return WiFi.SSID();
        case 2:
            return WiFi.localIP().toString();
        case 3:
            return " RSSI: " + String(WiFi.RSSI()) + " dB";
    }

    return "";
}

void InternetRadio::UpdateMQTT()
{
    if(!_mqtt.Ready())
        return;

    JsonDocument payload;

    if(_streamState.load() == StreamState::Playing)
    {
        payload["Station"] = _playing.name;
        payload["URL"] = _playing.url;
        payload["Title"] = _streamTitle;
        payload["BytesPlayed"] = String(_bytesPlayed.load());
    }
    else
    {
        payload["Station"] = "Not connected";
        payload["URL"] = "-";
        payload["Title"] = "";
        payload["BytesPlayed"] = String(0);
    }

    Mqtt::Publish(payload, "Internetradio");

    JsonDocument payload2;
    payload2["Country"] = countries[_seekCountry];
    payload2["Category"] = categories[_seekCategory];

    if(haveSeekStation())
        payload2["SeekStation"] = _stations[_seekIndex].name;
    else
        payload2["SeekStation"] = "No stations";

    Mqtt::Publish(payload2, "Internetradio", false, SELECT);
}

void InternetRadio::WebState(JsonObject out)
{
    out["type"] = "inet";

    switch(_streamState.load())
    {
        case StreamState::Playing:    out["state"] = "playing"; break;
        case StreamState::Connecting: out["state"] = "connecting"; break;
        case StreamState::Failed:     out["state"] = "failed"; break;
        default:                      out["state"] = "idle"; break;
    }

    out["station"] = _playing.name;
    out["url"] = _playing.url;
    out["title"] = _streamTitle;
    out["bytes"] = _bytesPlayed.load();
    out["volume"] = 100 - (int)MP3Player.GetVolume();
    out["volumeMax"] = 100;
    out["preset"] = _current_station_preset;

    JsonArray presets = out["presets"].to<JsonArray>();
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        presets.add(_presets[i].name);

    JsonObject search = out["search"].to<JsonObject>();
    search["on"] = _seekmode;
    search["loading"] = _listLoading || _listRequestPending;
    search["country"] = countries[_seekCountry];
    search["category"] = categories[_seekCategory];
    search["page"] = _seekPage;
    search["index"] = _seekIndex;

    JsonArray countryList = search["countries"].to<JsonArray>();
    for(const String &country : countries)
        countryList.add(country);

    JsonArray categoryList = search["categories"].to<JsonArray>();
    for(const String &category : categories)
        categoryList.add(category);

    JsonArray stationList = search["stations"].to<JsonArray>();
    for(const Station &station : _stations)
        stationList.add(station.name);
}

void InternetRadio::changeVolume(int steps)
{
    if(steps == 0)
        return;

    MP3Player.ChangeVolume(steps);
    _volumeDirty = true;
    _volumeShownUntil = millis() + 2000UL;
}

void InternetRadio::enterSeekMode()
{
    if(_seekmode)
        return;

    pmLogging.LogLn("Station search on");
    _seekmode = true;

    if(_stations.empty() && !_listLoading)
        scheduleListRequest(0);
}

void InternetRadio::leaveSeekMode()
{
    if(!_seekmode)
        return;

    pmLogging.LogLn("Station search off");
    _seekmode = false;
    _listRequestPending = false;
    _stationSwitchPending = false;
}

// The list is fetched once the filter has been at rest for a moment, so that
// stepping through several categories causes only one download.
void InternetRadio::scheduleListRequest(unsigned long delayMs)
{
    _seekPage = 0;
    _listRequestPending = true;
    _listRequestAt = millis() + delayMs;
}

void InternetRadio::scheduleStationSwitch()
{
    _stationSwitchPending = true;
    _stationSwitchAt = millis() + StationSwitchDelayMs;
}

void InternetRadio::requestStationList(int page, Select select, bool playOnArrival)
{
    _listRequestPending = false;

    String url = String(StationSearchUrl) + "?limit=" + String(StationsPerPage) + "&offset=" + String(page * StationsPerPage);

    if(_seekCountry > 0)
        url += "&countrycode=" + countries[_seekCountry];

    if(_seekCategory > 0)
        url += "&tagList=" + categories[_seekCategory];

    url += "&hidebroken=true&order=clickcount&reverse=true";

    uint32_t serial = ++_listSerial;
    _listLoading = true;
    _listRequestAt = millis();

    // The download runs in the network task, the result comes back to the main loop
    bool posted = NetQueue.Post([this, url, serial, page, select, playOnArrival]() {
        std::shared_ptr<std::vector<Station>> stations = std::make_shared<std::vector<Station>>();
        bool ok = fetchStations(url, *stations);

        UiQueue.Post([this, serial, page, select, playOnArrival, ok, stations]() {
            onStationList(serial, page, select, playOnArrival, ok, stations);
        });
    });

    if(!posted)
        _listLoading = false;
}

void InternetRadio::onStationList(uint32_t serial, int page, Select select, bool playOnArrival, bool ok, std::shared_ptr<std::vector<Station>> stations)
{
    // An answer to an outdated request
    if(serial != _listSerial)
        return;

    _listLoading = false;

    if(!ok)
    {
        pmLogging.LogLn("Could not load the station list");
        return;
    }

    pmLogging.LogLn("Station list page " + String(page) + ": " + String(stations->size()) + " stations");

    if(stations->empty() && page > 0)
    {
        // Past the last page: start over
        requestStationList(0, Select::First, playOnArrival);
        return;
    }

    _stations = std::move(*stations);
    _seekPage = page;
    _seekIndex = (select == Select::Last && !_stations.empty()) ? (int)_stations.size() - 1 : 0;

    announceStationNames();

    // Arriving on a new page by "next/previous station" plays right away
    if(playOnArrival && _seekmode && haveSeekStation())
        scheduleStationSwitch();

    UpdateMQTT();
}

// Runs in the network task
bool InternetRadio::fetchStations(const String &url, std::vector<Station> &out)
{
    pmLogging.LogLn("[HTTP] URL... : " + url);

    WiFiClient client;
    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setConnectTimeout(5000);
    http.setTimeout(8000);
    http.setUserAgent(UserAgent);

    if(!http.begin(client, url))
        return false;

    int httpCode = http.GET();
    if(httpCode != HTTP_CODE_OK)
    {
        pmLogging.LogLn("[HTTP] GET... failed: " + (httpCode < 0 ? HTTPClient::errorToString(httpCode) : String(httpCode)));
        http.end();
        return false;
    }

    // Only keep the fields that are needed, the full answer is large
    JsonDocument filter;
    filter[0]["name"] = true;
    filter[0]["url"] = true;
    filter[0]["url_resolved"] = true;
    filter[0]["hls"] = true;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if(error)
    {
        pmLogging.LogLn("[HTTP] invalid station list: " + String(error.c_str()));
        return false;
    }

    for(JsonVariant item : doc.as<JsonArray>())
    {
        String name = item["name"] | "";
        String streamUrl = item["url_resolved"] | "";
        if(streamUrl.length() == 0)
            streamUrl = item["url"] | "";

        name.trim();

        // HLS playlists cannot be played by the VS1053
        bool hls = (item["hls"] | 0) != 0 || streamUrl.indexOf(".m3u8") >= 0;

        if(name.length() > 0 && streamUrl.startsWith("http") && !hls)
            out.push_back({name, streamUrl});
    }

    return true;
}

void InternetRadio::announceStationNames()
{
    std::shared_ptr<std::vector<String>> names = std::make_shared<std::vector<String>>();
    for(const Station &s : _stations)
        names->push_back(s.name);

    _stationNames = names;

    if(names->empty() || !_mqtt.Ready())
        return;

    NetQueue.Post([names]() {
        if(pmCommonLib.MQTTConnector.isActive())
            pmCommonLib.MQTTConnector.SetupSelect("SeekStation", "Internetradio", "", "mdi:radio", *names);
    });
}

void InternetRadio::SwitchPreset(uint8_t num)
{
    if(num >= Config::PRESET_COUNT)
        return;

    pmLogging.LogLn("InternetRadio::SwitchPreset to " + String(num));
    _current_station_preset = num;

    // During station search the preset buttons only choose the slot that
    // "save preset" writes to.
    if(_seekmode)
    {
        if(TunerButtons.SavePresetButtonPressed && _playing.url.length() > 0)
        {
            pmLogging.LogLn("Saving " + _playing.name + " as preset " + String(num + 1));
            _presets[num] = _playing;
            _presetsVersion++;
            SavePresets();
        }
        return;
    }

    play(_presets[num]);
    UpdateMQTT();
}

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
            enterSeekMode();
            _seekCategory = RadioLogic::WrapIndex(_seekCategory + 1, (int)categories.size());
            pmLogging.LogLn("Category: " + categories[_seekCategory]);
            scheduleListRequest(ListRequestDelayMs);
            break;
        case Command::StepDown:
            enterSeekMode();
            _seekCategory = RadioLogic::WrapIndex(_seekCategory - 1, (int)categories.size());
            pmLogging.LogLn("Category: " + categories[_seekCategory]);
            scheduleListRequest(ListRequestDelayMs);
            break;
        case Command::BigStepUp:
            enterSeekMode();
            _seekCountry = RadioLogic::WrapIndex(_seekCountry + 1, (int)countries.size());
            pmLogging.LogLn("Country: " + countries[_seekCountry]);
            scheduleListRequest(ListRequestDelayMs);
            break;
        case Command::BigStepDown:
            enterSeekMode();
            _seekCountry = RadioLogic::WrapIndex(_seekCountry - 1, (int)countries.size());
            pmLogging.LogLn("Country: " + countries[_seekCountry]);
            scheduleListRequest(ListRequestDelayMs);
            break;

        case Command::SeekUp:
            enterSeekMode();

            // Still waiting for a list
            if(_listLoading || _listRequestPending || _stations.empty())
                break;

            if(_seekIndex + 1 < (int)_stations.size())
            {
                _seekIndex++;
                scheduleStationSwitch();
            }
            else
            {
                requestStationList(_seekPage + 1, Select::First, true);
            }
            break;

        case Command::SeekDown:
            enterSeekMode();

            if(_listLoading || _listRequestPending || _stations.empty())
                break;

            if(_seekIndex > 0)
            {
                _seekIndex--;
                scheduleStationSwitch();
            }
            else if(_seekPage > 0)
            {
                requestStationList(_seekPage - 1, Select::Last, true);
            }
            else
            {
                _seekIndex = (int)_stations.size() - 1;
                scheduleStationSwitch();
            }
            break;

        case Command::SeekStop:
            if(_seekmode)
                leaveSeekMode();
            else
                enterSeekMode();
            break;

        default:
            break;
    }
}

void InternetRadio::Loop()
{
    if(!_running)
        return;

    unsigned long now = millis();

    // Pick up a new title from the audio task
    uint32_t titleSerial = _titleSerial;
    if(titleSerial != _seenTitleSerial)
    {
        _seenTitleSerial = titleSerial;

        char title[sizeof(_sharedTitle)];
        {
            Lock lock(_shared);
            strlcpy(title, _sharedTitle, sizeof(title));
        }

        if(_streamTitle != title)
        {
            _streamTitle = title;
            _streamTitle.trim();
            pmLogging.LogLn("Now playing: " + _streamTitle);

            clockdisplaypage = 0;
            clockdisplaypagetimer = now;
            UpdateMQTT();
        }
    }

    // The title page stays longer than the WiFi info pages
    unsigned long pagetime = clockdisplaypage == 0 ? 30000UL : 5000UL;
    if((now - clockdisplaypagetimer) > pagetime)
    {
        clockdisplaypage++;
        if(clockdisplaypage >= 4)
            clockdisplaypage = 0;

        clockdisplaypagetimer = now;
    }

    if(now - _mqtttimer > 15000UL)
    {
        _mqtttimer = now;

        // Copies, because the setup runs in the network task
        std::shared_ptr<std::vector<String>> names = _stationNames;
        std::vector<String> countryList = countries;
        std::vector<String> categoryList = categories;

        _mqtt.Ensure([names, countryList, categoryList]() {
            if(!pmCommonLib.MQTTConnector.SetupSensor("Station", "Internetradio", "", "", "mdi:radio"))
            {
                pmLogging.LogLn("Could not setup Internetradio mqtt!");
                return false;
            }

            pmCommonLib.MQTTConnector.SetupSensor("Title", "Internetradio", "", "", "mdi:music");
            pmCommonLib.MQTTConnector.SetupSensor("BytesPlayed", "Internetradio", "data_size", "B", "mdi:radio");
            pmCommonLib.MQTTConnector.SetupSensor("URL", "Internetradio", "", "", "");

            pmCommonLib.MQTTConnector.SetupSelect("Country", "Internetradio", "", "mdi:radio", countryList);
            pmCommonLib.MQTTConnector.SetupSelect("Category", "Internetradio", "", "mdi:radio", categoryList);

            if(!names->empty())
                pmCommonLib.MQTTConnector.SetupSelect("SeekStation", "Internetradio", "", "mdi:radio", *names);

            pmLogging.LogLn("Internetradio Sensor mqtt setup done!");
            return true;
        });

        UpdateMQTT();
    }

    if(now - _signaltimer > 1000)
    {
        // RSSI() is 0 without a connection
        if(WiFi.isConnected())
            SignalIndicator.SetValue(WiFi.RSSI());
        else
            SignalIndicator.Rest();
        _signaltimer = now;
    }

    // The dial sets the volume
    if(now - _lastRotaryRead > 100UL)
    {
        _lastRotaryRead = now;
        int64_t rotary = RotaryEncoder.GetCounter();
        if(rotary != _lastRotaryCount)
        {
            changeVolume((int)(rotary - _lastRotaryCount) * 2);
            _lastRotaryCount = rotary;
        }
    }

    if(_listRequestPending && (int32_t)(now - _listRequestAt) >= 0)
        requestStationList(0, Select::First, false);

    // The answer got lost (queue full): allow a new request
    if(_listLoading && now - _listRequestAt > 30000UL)
        _listLoading = false;

    if(_stationSwitchPending && (int32_t)(now - _stationSwitchAt) >= 0)
    {
        _stationSwitchPending = false;

        if(haveSeekStation())
        {
            play(_stations[_seekIndex]);

            if(TunerButtons.SavePresetButtonPressed)
            {
                pmLogging.LogLn("Saving " + _playing.name + " as preset " + String(_current_station_preset + 1));
                _presets[_current_station_preset] = _playing;
                _presetsVersion++;
                SavePresets();
            }

            UpdateMQTT();
        }
    }
}

void InternetRadio::SetSeekCountry(String country)
{
    for(size_t i = 0; i < countries.size(); i++)
    {
        if(countries[i] == country)
        {
            _seekCountry = (int)i;
            scheduleListRequest(0);
            return;
        }
    }
}

void InternetRadio::SetSeekCategory(String category)
{
    for(size_t i = 0; i < categories.size(); i++)
    {
        if(categories[i] == category)
        {
            _seekCategory = (int)i;
            scheduleListRequest(0);
            return;
        }
    }
}

void InternetRadio::SetStation(String name)
{
    for(size_t i = 0; i < _stations.size(); i++)
    {
        if(_stations[i].name == name)
        {
            _seekIndex = (int)i;
            _stationSwitchPending = true;
            _stationSwitchAt = millis();
            return;
        }
    }
}

bool InternetRadio::ValidStation(const Station &station)
{
    return RadioLogic::ValidStationName(station.name.c_str()) && RadioLogic::ValidStreamUrl(station.url.c_str());
}

void InternetRadio::StationsJson(JsonArray out)
{
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        JsonObject station = out.add<JsonObject>();
        station["name"] = _presets[i].name;
        station["url"] = _presets[i].url;
    }
}

bool InternetRadio::SetPresets(const Station list[Config::PRESET_COUNT])
{
    Station cleaned[Config::PRESET_COUNT];

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        cleaned[i] = list[i];
        cleaned[i].name.trim();
        cleaned[i].url.trim();

        if(!ValidStation(cleaned[i]))
            return false;
    }

    // Is the station of the current preset button what is playing right now?
    bool onPreset = _running && !_seekmode && _playing.url == _presets[_current_station_preset].url;

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        _presets[i] = cleaned[i];

    _presetsVersion++;

    if(onPreset && _presets[_current_station_preset].url != _playing.url)
    {
        // The playing station may only have moved to another button
        int moved = -1;
        for(uint8_t i = 0; i < Config::PRESET_COUNT && moved < 0; i++)
        {
            if(_presets[i].url == _playing.url)
                moved = i;
        }

        if(moved >= 0)
        {
            _current_station_preset = (uint8_t)moved;
        }
        else
        {
            // The button got a new address: follow it
            play(_presets[_current_station_preset]);
        }
    }

    // Possibly renamed
    if(onPreset)
        _playing.name = _presets[_current_station_preset].name;

    SavePresets();

    if(onPreset)
        UpdateMQTT();

    return true;
}

void InternetRadio::PlayUrl(const String &name, const String &url)
{
    Station station = {name, url};
    station.name.trim();
    station.url.trim();

    if(!_running || !ValidStation(station))
        return;

    _stationSwitchPending = false;
    play(station);
    UpdateMQTT();
}

void InternetRadio::LoadPresets()
{
    pmLogging.LogLn("Loading internetradio presets");

    Preferences _prefs;
    if(!_prefs.begin(PrefsName, false))
    {
        pmLogging.LogLn("unable to open preferences");
        return;
    }

    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String name = _prefs.getString(String("STATIONNAME_" + String(i)).c_str(), "");
        String url = _prefs.getString(String("STATIONURL_" + String(i)).c_str(), "");

        // Slots that were never saved keep the built-in station
        if(name != "" && url.startsWith("http"))
            _presets[i] = {name, url};
    }

    uint16_t last = _prefs.getUShort("LASTPRESET", 0);
    _current_station_preset = last < Config::PRESET_COUNT ? (uint8_t)last : 0;

    MP3Player.SetVolume(_prefs.getUChar("VOLUME", MP3Player.GetVolume()));

    _prefs.end();
}

void InternetRadio::SavePresets()
{
    pmLogging.LogLn("Saving internetradio");

    Preferences _prefs;
    if(!_prefs.begin(PrefsName, false))
    {
        pmLogging.LogLn("Could not open preferences " + String(PrefsName));
        return;
    }

    // Only changed values are written, to spare the flash
    for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
    {
        String nameKey = "STATIONNAME_" + String(i);
        String urlKey = "STATIONURL_" + String(i);

        if(_prefs.getString(nameKey.c_str(), "") != _presets[i].name)
            _prefs.putString(nameKey.c_str(), _presets[i].name);

        if(_prefs.getString(urlKey.c_str(), "") != _presets[i].url)
            _prefs.putString(urlKey.c_str(), _presets[i].url);
    }

    if(_prefs.getUShort("LASTPRESET", 0xFFFF) != _current_station_preset)
        _prefs.putUShort("LASTPRESET", _current_station_preset);

    if(_volumeDirty || !_prefs.isKey("VOLUME"))
    {
        _prefs.putUChar("VOLUME", MP3Player.GetVolume());
        _volumeDirty = false;
    }

    _prefs.end();
}
