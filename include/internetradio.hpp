#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "mqtt_state.hpp"
#include "pins.h"
#include "player.hpp"
#include "station.hpp"
#include "station_search.hpp"
#include "stream_player.hpp"

#ifndef INTERNETRADIO_H
#define INTERNETRADIO_H

// Internet radio as an audio source: presets, keys, displays and Home
// Assistant. Only used from the main loop task.
//
//   StreamPlayer    plays a stream, in a task of its own
//   StationSearch   finding stations by country and category
class InternetRadio : public Player
{
    private:
        // Page of the clock display: title or station, then three about the WiFi
        static const uint8_t DisplayPages = 4;
        static const unsigned long TitlePageMs = 30000UL;
        static const unsigned long InfoPageMs = 5000UL;

        static const uint32_t VolumeShownMs = 2000;

        Station _presets[Config::PRESET_COUNT] = {
            {"HR-Info", "http://dispatcher.rndfnk.com/hr/hrinfo/live/mp3/high"},
            {"Deutschlandfunk", "http://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"},
            {"Bayern3", "http://dispatcher.rndfnk.com/br/br3/live/mp3/low"},
            {"Hessen3", "http://dispatcher.rndfnk.com/hr/hr3/live/mp3/48/stream.mp3"},
            {"Radio 1A Rock", "http://stream.1a-webradio.de/saw-rock/"},
            {"Bayern Klassik", "http://dispatcher.rndfnk.com/br/brklassik/live/mp3/low"},
            {"RBB", "http://dispatcher.rndfnk.com/rbb/rbb888/live/mp3/mid"},
            {"NRW Rockradio", "http://rnrw.cast.addradio.de/rnrw-0182/deinrock/low/stream.mp3"}};


        uint8_t _currentPreset = 0;
        uint32_t _presetsVersion = 0;   // changes whenever a preset changes
        bool _running = false;

        StreamPlayer _stream;
        StationSearch _search{[this]() { onNewStationList(); }};

        Station _playing;           // what the stream player has been asked to play
        String _streamTitle;        // "Artist - Song" from the stream, if it sends one

        uint8_t _displayPage = 0;
        unsigned long _displayPageSince = 0;

        RadioLogic::IntervalTimer _signalTimer{1000};
        RadioLogic::IntervalTimer _mqttTimer{15000};
        RadioLogic::IntervalTimer _dialTimer{100};

        int64_t _lastRotaryCount = 0;
        RadioLogic::OneShotTimer _volumeShown;  // pending while the display shows the volume
        bool _volumeDirty = false;

        MqttEntities _mqtt;

        void play(const Station &station);
        void followPlayingStation();
        void saveAsPreset(uint8_t preset);
        void changeVolume(int steps);
        static int volumePercent();
        void showDisplayPage(uint8_t page, unsigned long now);

        void updateTitle(unsigned long now);
        void turnDisplayPage(unsigned long now);
        void updateSignalMeter();
        void pollDial();
        void playSelection();

        void announceEntities();
        void onNewStationList();
        void updateMqtt();

        String statusText() const;
        const char *stateName() const;

        void loadPresets();
        void savePresets();

    public:
        InternetRadio();

        uint8_t Start() override;
        void Stop() override;
        void Loop() override;
        void HandleCommand(Command cmd) override;
        void SwitchPreset(uint8_t num) override;
        bool HasPresets() const override { return true; }
        uint8_t CurrentPreset() const override { return _currentPreset; }
        String GetFreqDisplayText() override;
        String GetClockDisplayText() override;
        void DisplayInfo() override;
        void WebState(JsonObject out) override;

        // Station search, also used by the Home Assistant selects
        void SetSeekCountry(const String &country) { _search.SelectCountry(country); }
        void SetSeekCategory(const String &category) { _search.SelectCategory(category); }
        void SetStation(const String &name) { _search.SelectStation(name); }

        // Station presets, as edited on the web page
        void StationsJson(JsonArray out);
        // Replaces all presets. Nothing changes unless every entry is valid.
        bool SetPresets(const Station list[Config::PRESET_COUNT]);
        // Plays an address without storing it anywhere
        void PlayUrl(const Station &station);
        uint32_t PresetsVersion() const { return _presetsVersion; }
};

#endif
