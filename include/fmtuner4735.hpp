#include <Arduino.h>
#include <Wire.h>
#include <SI4735.h>
#include <Preferences.h>
#include "dacindicator.hpp"
#include "menu.hpp"
#include "pmCommonLib.hpp"
#include "pins.h"
#include "player.hpp"
#include "taskqueue.hpp"

#ifndef FMTUNER4735_H
#define FMTUNER4735_H

#define AM_FUNCTION 1
#define FM_FUNCTION 0


#define FM_BAND_TYPE 0
#define MW_BAND_TYPE 1
#define SW_BAND_TYPE 2
#define LW_BAND_TYPE 3

// Si4735 tuner for LW, MW, SW and FM. Only used from the main loop task.
class FMTuner4735 : public Player
{
    private:
        enum class Seek : uint8_t { Off, Up, Down };

        static const uint8_t BandCount = 7;
        static const uint8_t DefaultBand = 5;       // UKW

        // A station counts as found above this signal level (dBuV)
        static const uint8_t SeekRssiThreshold = 23;
        // Scan: stay on a found station this long, then continue
        static const unsigned long SeekHoldMs = 6000UL;
        static const unsigned long SeekStepMs = 100UL;

        SI4735  *_radio = nullptr;
        bool _active = false;       // tuner chip found
        bool _running = false;      // tuner is the current audio source

        MqttEntities _mqtt;
        static bool setupMQTT();
        void sendMQTTState();

        uint16_t currentFrequency = 0;
        uint16_t previousFrequency = 0;
        uint8_t _rssi = 0;
        uint8_t _snr = 0;

        uint16_t _volume = 63;

        Seek _seekmode = Seek::Off;
        unsigned long _seekStepTimer = 0;
        unsigned long _seekHoldSince = 0;
        bool _seekHolding = false;

        uint8_t _current_station_preset = 0;
        uint16_t _station_presets[Config::PRESET_COUNT] = {0};

        int8_t _currentBand = -1;               // -1: no band selected yet
        uint8_t _requestedBand = DefaultBand;
        uint8_t _smallstep = 10;
        uint8_t _step = 50;
        unsigned long _lastSignalUpdate = 0;
        unsigned long _lastMQTTUpdate = 0;

        String RDSMessage;
        String RDSStationName;
        String RDSTime;
        unsigned long _lastRDSUpdate = 0;

        uint8_t clockdisplaypage = 0;
        unsigned long clockdisplaypagetimer = 0;

        // A frequency change is acted upon once the dial has been at rest
        unsigned long _frequencyChangedAt = 0;

        unsigned long _lastRotaryRead = 0;
        int64_t _lastRotaryCount = 0;

        typedef struct
        {
            uint8_t idx;      // SI473X device bandwidth index
            const char *desc; // bandwidth description
        } Bandwidth;

        Bandwidth bandwidthAM[7] = {
            {4, "1.0"},
            {5, "1.8"},
            {3, "2.0"},
            {6, "2.5"},
            {2, "3.0"},
            {1, "4.0"},
            {0, "6.0"}
        };

        Bandwidth bandwidthFM[5] = {
            {0, "AUT"}, // Automatic - default
            {1, "110"}, // Force wide (110 kHz) channel filter.
            {2, " 84"},
            {3, " 60"},
            {4, " 40"}};

        int tabAmStep[6] = {1,    // 0
                        5,    // 1
                        9,    // 2
                        10,   // 3
                        50,   // 4
                        100}; // 5

        int tabFmStep[3] = {10, 20, 50};

        typedef struct
        {
            const char *bandName;   // Band description
            uint8_t bandType;       // Band type (FM, MW or SW)
            uint16_t minimumFreq;   // Minimum frequency of the band
            uint16_t maximumFreq;   // maximum frequency of the band
            uint16_t currentFreq;   // Default frequency or current frequency
            int8_t currentStepIdx;  // Idex of tabStepAM:  Defeult frequency step (See tabStepAM)
            int8_t bandwidthIdx;    // Index of the table bandwidthFM, bandwidthAM or bandwidthSSB;
            uint8_t disableAgc;
            int8_t agcIdx;
            int8_t agcNdx;
            int8_t avcIdx;
            int8_t softMuteMaxAttenuation;
        } Band;

        Band _bands[BandCount] = {
            {"LW", LW_BAND_TYPE, 150, 279, 150, 3, 4, 0, 0, 0, 32, 0},
            {"MW", MW_BAND_TYPE, 300, 3500, 783, 2, 4, 0, 0, 0, 32, 0},
            {"SW1", SW_BAND_TYPE, 4000, 5500, 4885, 1, 4, 1, 0, 0, 32, 0},
            {"SW2", SW_BAND_TYPE, 5500, 6500, 6000, 1, 4, 1, 0, 0, 32, 0},
            {"SW3", SW_BAND_TYPE, 7200, 8000, 7200, 1, 4, 1, 0, 0, 40, 0},
            {"UKW", FM_BAND_TYPE, 8790, 10800, 10390, 0, 0, 1, 0, 0, 0, 0},
            {"ALL", SW_BAND_TYPE, 150, 30000, 15000, 0, 4, 1, 0, 0, 48, 0} // All band. LW, MW and SW (from 150kHz to 30MHz)
        };

        bool bandValid() const { return _currentBand >= 0 && _currentBand < BandCount; }

        void applyBand(uint8_t bandIdx);
        uint16_t setFrequency(int32_t freq);
        void step(int32_t delta);
        void startSeek(Seek direction);
        void seekLoop(unsigned long now);
        void clearRDS();
        void checkRDS();
        void readSignal();

        void SaveCurrentChannel(uint8_t preset);
        void SavePresets();
        void LoadPresets();

    public:
        FMTuner4735();

        // Band (0 = LW ... 5 = UKW) to use. Takes effect immediately when the
        // tuner is running, otherwise at the next Start().
        void SelectBand(uint8_t band);

        uint8_t Start() override;
        void Stop() override;
        void Loop() override;
        void HandleCommand(Command cmd) override;
        void SwitchPreset(uint8_t num) override;
        bool HasPresets() override { return true; }
        uint8_t CurrentPreset() override { return _current_station_preset; }
        String GetFreqDisplayText() override;
        String GetClockDisplayText() override;
        uint8_t FreqDisplayFont() override { return 1; }
        void DisplayInfo() override;
        void WebState(JsonObject out) override;

        // Tunes to a frequency of the current band (FM: 10 kHz units, AM: kHz)
        void TuneTo(uint16_t frequency);
};

#endif
