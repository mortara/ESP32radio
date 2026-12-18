#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <atomic>
#include <memory>
#include <vector>
#include "vs1053.hpp"
#include "dacindicator.hpp"
#include "pmCommonLib.hpp"
#include "pins.h"
#include "player.hpp"
#include "taskqueue.hpp"
#include <radio_logic.h>

#ifndef INTERNETRADIO_H
#define INTERNETRADIO_H

// Internet radio: plays MP3/AAC streams through the VS1053.
//
// The public interface and everything not marked otherwise is used from the
// main loop task only. The stream itself is read by a separate audio task so
// that slow displays or buttons can never starve the decoder.
class InternetRadio : public Player
{
    public:
        struct Station
        {
            String name;
            String url;
        };

    private:
        enum class StreamState : uint8_t { Idle, Connecting, Playing, Failed };

        // ---- shared between main loop and audio task ----------------------
        SemaphoreHandle_t _shared = nullptr;        // guards _requestUrl and _sharedTitle
        String _requestUrl;
        char _sharedTitle[RadioLogic::IcyParser::TitleSize] = {0};
        std::atomic<uint32_t> _requestSerial{0};    // changes with every new stream request
        std::atomic<uint32_t> _titleSerial{0};      // changes with every new stream title
        std::atomic<bool> _wantPlay{false};
        std::atomic<StreamState> _streamState{StreamState::Idle};
        std::atomic<uint32_t> _bytesPlayed{0};

        // ---- audio task only ----------------------------------------------
        static const size_t StreamBufferSize = 1024;
        static const unsigned long NoDataTimeoutMs = 10000UL;
        static const unsigned long ReconnectDelayMs = 3000UL;

        TaskHandle_t _audioTask = nullptr;
        HTTPClient _http;
        WiFiClient _plainClient;
        WiFiClientSecure *_secureClient = nullptr;
        WiFiClient *_stream = nullptr;
        RadioLogic::IcyParser _icy;
        uint8_t _buffer[StreamBufferSize];
        size_t _bufferLen = 0;
        size_t _bufferPos = 0;
        unsigned long _lastData = 0;

        static void audioTaskEntry(void *self);
        void audioTask();
        bool openStream(const String &url);
        void closeStream();
        bool pumpStream();
        void logFromAudioTask(const String &text);

        // ---- main loop only -----------------------------------------------
        Station _presets[Config::PRESET_COUNT] = {
            {"HR-Info", "http://dispatcher.rndfnk.com/hr/hrinfo/live/mp3/high"},
            {"Deutschlandfunk", "http://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"},
            {"Bayern3", "http://dispatcher.rndfnk.com/br/br3/live/mp3/low"},
            {"Hessen3", "http://dispatcher.rndfnk.com/hr/hr3/live/mp3/48/stream.mp3"},
            {"Radio 1A Rock", "http://stream.1a-webradio.de/saw-rock/"},
            {"Bayern Klassik", "http://dispatcher.rndfnk.com/br/brklassik/live/mp3/low"},
            {"RBB", "http://dispatcher.rndfnk.com/rbb/rbb888/live/mp3/mid"},
            {"NRW Rockradio", "http://rnrw.cast.addradio.de/rnrw-0182/deinrock/low/stream.mp3"}};

        uint8_t _current_station_preset = 0;
        uint32_t _presetsVersion = 0;   // changes whenever a preset changes
        bool _running = false;

        Station _playing;           // what the audio task has been asked to play
        String _streamTitle;        // "Artist - Song" from the stream, if it sends one
        uint32_t _seenTitleSerial = 0;

        uint8_t clockdisplaypage = 0;
        unsigned long clockdisplaypagetimer = 0;
        unsigned long _signaltimer = 0;
        unsigned long _mqtttimer = 0;

        unsigned long _lastRotaryRead = 0;
        int64_t _lastRotaryCount = 0;
        unsigned long _volumeShownUntil = 0;
        bool _volumeDirty = false;

        // Station search
        static const uint8_t StationsPerPage = 10;
        static const unsigned long ListRequestDelayMs = 1500UL;
        static const unsigned long StationSwitchDelayMs = 1500UL;

        enum class Select : uint8_t { First, Last };

        std::vector<Station> _stations;                         // current page of search results
        std::shared_ptr<std::vector<String>> _stationNames;     // the same, for the MQTT select
        int _seekIndex = 0;
        int _seekPage = 0;
        int _seekCountry = 0;
        int _seekCategory = 0;
        bool _seekmode = false;

        bool _listRequestPending = false;
        unsigned long _listRequestAt = 0;
        bool _listLoading = false;
        uint32_t _listSerial = 0;

        bool _stationSwitchPending = false;
        unsigned long _stationSwitchAt = 0;

        std::vector<String> countries = std::vector<String>({"ALL", "DE", "US", "FR", "GB", "IT", "CA", "JP", "SE", "IE"});
        std::vector<String> categories = std::vector<String>({"ALL", "pop", "music", "news", "rock", "classical", "talk", "hits", "radio"});

        MqttEntities _mqtt;

        void play(const Station &station);
        void enterSeekMode();
        void leaveSeekMode();
        void scheduleListRequest(unsigned long delayMs);
        void requestStationList(int page, Select select, bool playOnArrival);
        void onStationList(uint32_t serial, int page, Select select, bool playOnArrival, bool ok, std::shared_ptr<std::vector<Station>> stations);
        void scheduleStationSwitch();
        void changeVolume(int steps);
        void announceStationNames();
        bool haveSeekStation() const { return _seekIndex >= 0 && _seekIndex < (int)_stations.size(); }
        String statusText();

        // Runs in the network task
        static bool fetchStations(const String &url, std::vector<Station> &out);

        void LoadPresets();
        void SavePresets();

    public:
        InternetRadio();

        uint8_t Start() override;
        void Stop() override;
        void Loop() override;
        void HandleCommand(Command cmd) override;
        void SwitchPreset(uint8_t num) override;
        bool HasPresets() override { return true; }
        uint8_t CurrentPreset() override { return _current_station_preset; }
        String GetFreqDisplayText() override;
        String GetClockDisplayText() override;
        void DisplayInfo() override;
        void WebState(JsonObject out) override;

        void UpdateMQTT();

        // Station search, also used by the Home Assistant selects
        void SetSeekCountry(String country);
        void SetSeekCategory(String category);
        void SetStation(String name);

        // Station presets, as edited on the web page
        static bool ValidStation(const Station &station);
        void StationsJson(JsonArray out);
        // Replaces all presets. Nothing changes unless every entry is valid.
        bool SetPresets(const Station list[Config::PRESET_COUNT]);
        // Plays an address without storing it anywhere
        void PlayUrl(const String &name, const String &url);
        uint32_t PresetsVersion() const { return _presetsVersion; }
};

#endif
