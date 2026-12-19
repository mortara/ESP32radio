#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Preferences.h>
#include <atomic>

#ifndef RADIO_H
#define RADIO_H

#include "pmCommonLib.hpp"
#include "pins.h"
#include "commands.hpp"
#include "taskqueue.hpp"
#include "player.hpp"
#include "clock.hpp"
#include "speaker.hpp"
#include "fmtuner4735.hpp"
#include "internetradio.hpp"
#include "channelswitch.hpp"
#include "vs1053.hpp"
#include "tunerbuttons.hpp"
#include "preselect_leds.hpp"
#include "preselect_buttons.hpp"
#include "channelbuttons.hpp"
#include "frequency_display.hpp"
#include "clock_display.hpp"
#include "dacindicator.hpp"
#include "rotary_encoder.hpp"
#include "temperature_sensor.hpp"
#include "power_sensor.hpp"
#include "clock_buttons.hpp"
#include "uptime_formatter.h"
#include "auxplayer.hpp"
#include "menu.hpp"
#include "FanController.hpp"
#include "webui.hpp"

#define INPUT_LW 1
#define INPUT_MW 2
#define INPUT_SW1 3
#define INPUT_SW2 4
#define INPUT_SW3 5
#define INPUT_FM 6
#define INPUT_AUX 7
#define INPUT_INET 8

#define OUTPUT_SI47XX 2
#define OUTPUT_VS1053 1
#define OUTPUT_AUX 3
#define OUTPUT_AUX2 4

// The radio as a whole. Unless noted otherwise everything here runs in the
// main loop task; see taskqueue.hpp for how the tasks work together.
class Radio
{

    private:
        TwoWire *_i2cwire = nullptr;
        Speaker *_spk = nullptr;

        ChannelSwitch *_channel = nullptr;
        FMTuner4735 *_fmtuner = nullptr;
        InternetRadio *_inetRadio = nullptr;

        // The current audio source, one of the players above or the aux input
        Player *_player = nullptr;

        PreselectLeds *_preselectLeds = nullptr;
        PreselectButtons *_preselectButtons = nullptr;
        ChannelButtons *_channelButtons = nullptr;
        Clock *_clock = nullptr;
        FrequencyDisplay *_freq_display = nullptr;

        ClockButtons *_clockButtons = nullptr;

        uint8_t _currentPreset = 0;
        uint8_t _currentInput = 0;  // The input button pressed on the radio
        uint8_t _currentOutput = 0; // The selected output channel

        bool setupdone = false;

        // Started in debug mode: the radio's hardware is not set up
        bool _debugMode = false;

        MqttEntities _mqtt;
        static bool setupMQTT();
        void sendMQTTState();

        unsigned long _lastClockUpdate = 0;
        unsigned long _lastDisplayUpdate = 0;
        unsigned long _lastMQTTUpdate = 0;

        String _frequencyDisplayText;
        String _clockDisplayText0;
        String _clockDisplayText1;

        FanController pwmFan1;
        bool _fanFailsafe = false;

        int _powersavemode = 0;

        // Firmware update over the air is running
        bool _otaActive = false;
        unsigned long _otaStartedAt = 0;

        // ---- network task -------------------------------------------------
        TaskHandle_t _netTask = nullptr;
        std::atomic<bool> _timeSyncRequested{true};     // true: sync right after boot
        bool _ntpStarted = false;
        unsigned long _lastRtcSync = 0;

        static void netTaskEntry(void *self);
        void netTask();
        void netTimeSync();
        void netWifiPowerSave();
        unsigned long _lastWifiSleepCheck = 0;
        unsigned long _wifiUpSince = 0;
        bool _wifiWasUp = false;
        static void mqttCallback(char *topic, uint8_t *payload, unsigned int length);

        void startNetTask();
        Command readInputs();
        void secondTick(unsigned long now);
        void handleMqttMessage(const String &topic, const String &msg);
        String buildWebState();
        unsigned long _lastWebState = 0;
        void publishStations();
        bool _stationsPublished = false;
        uint32_t _stationsVersion = 0;
        // A band scan started from the web page, and the input to return to
        bool _scanActive = false;
        uint8_t _scanReturnInput = 0;
        void scanI2C();
        void updatePresetLed();

    public:
        void Setup();

        // Instead of Setup() when the debug page asked for debug mode
        void SetupDebugMode();

        void Loop();
        void ExecuteCommand(Command cmd);

        // What the web page can do beyond the plain commands:
        // "country", "category", "station" (internet radio search), "tune"
        void HandleWebAction(const String &action, const String &value);

        // The stations page: store a whole preset list ("inet" or a tuner
        // band), or play one of its entries without storing it
        void SaveStations(const String &list, const String &json);
        void PlayStation(const String &list, const String &name, const String &value);
        // Scans a tuner band for its catalogue. An empty list stops the scan.
        void ScanBand(const String &list);

        void SwitchInput(uint8_t newinput);
        void ShowPercentage(int value, int max);
        void EnterPowerSaveMode(int lvl);
        void Stop();
        void Start();

        // Average duration of one main loop pass in ms, set by main.cpp
        float LoopTime = 0;

        // Started with clock button 8 held down: only WiFi and OTA are running
        bool OTAOnly = false;
};

extern Radio _radio;

#endif
