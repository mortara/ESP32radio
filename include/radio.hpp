#include <Arduino.h>
#include <Wire.h>
#include <atomic>

#ifndef RADIO_H
#define RADIO_H

#include "FanController.hpp"
#include "channelbuttons.hpp"
#include "channelswitch.hpp"
#include "clock.hpp"
#include "clock_buttons.hpp"
#include "commands.hpp"
#include "fmtuner4735.hpp"
#include "frequency_display.hpp"
#include "internetradio.hpp"
#include "mqtt_state.hpp"
#include "network_task.hpp"
#include "player.hpp"
#include "preselect_buttons.hpp"
#include "preselect_leds.hpp"
#include "speaker.hpp"

// The input buttons of the radio, in their order. LW .. FM are the bands of
// the tuner. The numbers are also used by the web page and Home Assistant.
enum class Input : uint8_t { None = 0, LW, MW, SW1, SW2, SW3, FM, Aux, Internet };

// The radio as a whole. Unless noted otherwise everything here runs in the
// main loop task; see taskqueue.hpp for how the tasks work together.
//
//   radio.cpp        start, main loop, commands and inputs
//   radio_web.cpp    what the web pages show and do
//   radio_mqtt.cpp   Home Assistant
class Radio
{
    private:
        // Channel of the relais board a source is connected to
        enum class Output : uint8_t { None = 0, Vs1053 = 1, Si47xx = 2, Aux = 3 };

        static const int MaxPowerSaveLevel = 2;

        // ---- hardware -----------------------------------------------------
        TwoWire *_i2cwire = nullptr;
        Speaker *_spk = nullptr;
        ChannelSwitch *_channel = nullptr;
        PreselectLeds *_preselectLeds = nullptr;
        PreselectButtons *_preselectButtons = nullptr;
        ChannelButtons *_channelButtons = nullptr;
        ClockButtons *_clockButtons = nullptr;
        Clock *_clock = nullptr;
        FrequencyDisplay *_freq_display = nullptr;
        FanController _fan;

        // ---- audio sources ------------------------------------------------
        FMTuner4735 *_fmtuner = nullptr;
        InternetRadio *_inetRadio = nullptr;

        // The current one of the players above or the aux input
        Player *_player = nullptr;

        uint8_t _currentPreset = 0;
        std::atomic<Input> _currentInput{Input::None};      // also read by the network task
        Output _currentOutput = Output::None;

        // ---- state --------------------------------------------------------
        bool _setupDone = false;
        // Started in debug mode: the radio's hardware is not set up
        bool _debugMode = false;
        bool _fanFailsafe = false;
        int _powerSaveLevel = 0;

        // Firmware update over the air is running
        bool _otaActive = false;
        unsigned long _otaStartedAt = 0;

        // A band scan started from the web page, and the input to return to
        bool _scanActive = false;
        Input _scanReturnInput = Input::None;

        String _frequencyDisplayText;
        String _clockDisplayText0;
        String _clockDisplayText1;

        unsigned long _lastSecondTick = 0;
        unsigned long _lastDisplayUpdate = 0;
        unsigned long _lastMQTTUpdate = 0;
        unsigned long _lastWebState = 0;
        bool _stationsPublished = false;
        uint32_t _stationsVersion = 0;

        MqttEntities _mqtt;
        NetworkTask _network;

        // The radio is set up and in normal operation
        bool operational() const { return _setupDone && !OTAOnly; }
        bool hasPresets() const { return _player != nullptr && _player->HasPresets(); }

        // ---- radio.cpp ----------------------------------------------------
        void beginTasks();
        void setupPlayers();
        void setupFrontPanel();

        bool updateInProgress();
        void readInputs();
        void finishBandScan();
        void takeRdsTime();
        void updateDisplays(unsigned long now);
        void secondTick();
        void controlFan();

        bool executeSystemCommand(Command cmd);
        bool executeInfoCommand(Command cmd);
        bool executeDeviceCommand(Command cmd);
        void selectPreset(uint8_t preset);
        void enterPowerSaveLevel(int level);
        void scanI2C();
        void updatePresetLed();

        void switchInput(Input input);
        void switchPlayer(Player *player);
        void switchOutput(Output output);

        // ---- radio_web.cpp ------------------------------------------------
        void updateWeb(unsigned long now);
        String buildWebState();
        void publishStations();
        bool saveInternetStations(JsonArrayConst list);
        bool saveTunerStations(const String &band, JsonArrayConst list);

        // ---- radio_mqtt.cpp -----------------------------------------------
        static bool setupMQTT();
        static void mqttCallback(char *topic, uint8_t *payload, unsigned int length);
        void handleMqttMessage(const String &topic, const String &msg);
        void updateMqtt(unsigned long now);
        void sendMQTTState();

    public:
        void Setup();

        // Instead of Setup() when the debug page asked for debug mode
        void SetupDebugMode();

        void Loop();
        void ExecuteCommand(Command cmd);

        // What the web page can do beyond the plain commands:
        // "theme", "country", "category", "station" (internet radio search), "tune"
        void HandleWebAction(const String &action, const String &value);

        // The stations page: store a whole preset list ("inet" or a tuner
        // band), or play one of its entries without storing it
        void SaveStations(const String &list, const String &json);
        void PlayStation(const String &list, const String &name, const String &value);
        // Scans a tuner band for its catalogue. An empty list stops the scan.
        void ScanBand(const String &list);

        // Average duration of one main loop pass in ms, set by main.cpp
        float LoopTime = 0;

        // Started with clock button 8 held down: only WiFi and OTA are running
        bool OTAOnly = false;
};

extern Radio _radio;

#endif
