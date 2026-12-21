#include <Arduino.h>
#include <Wire.h>
#include <SI4735.h>
#include <Preferences.h>
#include <vector>
#include <radio_logic.h>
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

// The library keeps some of its state to itself. This opens up what the tuner
// needs of it.
class Si4735Chip : public SI4735
{
    public:
        // setAM() only powers the chip up when the last mode was not AM. After
        // a powerDown() the mode has to be forgotten, or AM stays switched off.
        void ForgetMode() { lastMode = 0xFF; }

        // The library keeps the RDS station name across a frequency change
        void ForgetStationName() { clearRdsBuffer0A(); }

        // The name arrives in four parts of two characters. True once all of
        // them have been received since ForgetStationName().
        bool StationNameComplete() const
        {
            for(uint8_t i = 0; i < 8; i++)
            {
                if(rds_buffer0A[i] == 0)
                    return false;
            }
            return true;
        }

        // Frequency of the last getStatus(). Unlike getFrequency() this does
        // not cancel a running station search.
        uint16_t StatusFrequency()
        {
            currentWorkFrequency = ((uint16_t)currentStatus.resp.READFREQH << 8) | currentStatus.resp.READFREQL;
            return currentWorkFrequency;
        }

        // Raw blocks of the RDS group read by the last getRdsStatus()
        uint16_t RdsBlockA() const { return ((uint16_t)currentRdsStatus.resp.BLOCKAH << 8) | currentRdsStatus.resp.BLOCKAL; }
        uint16_t RdsBlockB() const { return ((uint16_t)currentRdsStatus.resp.BLOCKBH << 8) | currentRdsStatus.resp.BLOCKBL; }
        uint16_t RdsBlockC() const { return ((uint16_t)currentRdsStatus.resp.BLOCKCH << 8) | currentRdsStatus.resp.BLOCKCL; }
        uint16_t RdsBlockD() const { return ((uint16_t)currentRdsStatus.resp.BLOCKDH << 8) | currentRdsStatus.resp.BLOCKDL; }
};

// Si4735 tuner for LW, MW, SW and FM. Only used from the main loop task.
class FMTuner4735 : public Player
{
    public:
        // How a band scan ended. Interrupted: by operating the radio.
        enum class ScanEnd : uint8_t { None, Done, Cancelled, Interrupted, Failed, NotSaved };

    private:
        enum class Seek : uint8_t { Off, Up, Down };

        static const uint8_t BandCount = 7;
        static const uint8_t DefaultBand = 5;       // UKW

        // Scan: stay on a found station this long, then continue
        static const unsigned long SeekHoldMs = 6000UL;
        // How often the chip is asked whether its search has finished
        static const unsigned long SeekPollMs = 100UL;
        // A search that takes longer than this is given up
        static const unsigned long SeekTimeoutMs = 90000UL;

        // With a crystal the oscillator needs this long after power up before
        // the first tune command (AN332)
        static const uint16_t PowerUpDelayMs = 500;

        // Full scale of the signal meter (dBuV)
        static const uint8_t SignalMeterMax = 80;

        // Tuning meter (FM only): the needle is at the end of the scale with
        // the station this far off (kHz) ...
        static const int8_t TuningMeterMaxOffset = 60;
        // ... and stays in the middle below this level (dBuV), because noise
        // has a random offset
        static const uint8_t TuningMeterMinRssi = 12;

        // How often level and offset are read for the meters
        static const unsigned long SignalPollMs = 300UL;

        // The scales printed on the frequency meter, where they differ from
        // the limits of the band (in kHz). FM: Meters::FREQUENCY_FM_SCALE
        static const uint16_t DialLwMin = 150, DialLwMax = 350;
        static const uint16_t DialMwMin = 540, DialMwMax = 1600;

        Si4735Chip *_radio = nullptr;
        bool _active = false;       // tuner chip found
        bool _running = false;      // tuner is the current audio source
        bool _chipOn = false;       // chip is powered up
        String _chipInfo;           // part number and firmware of the chip

        MqttEntities _mqtt;
        static bool setupMQTT();
        void sendMQTTState();

        uint16_t currentFrequency = 0;
        uint16_t previousFrequency = 0;
        uint8_t _rssi = 0;
        uint8_t _snr = 0;
        // FM only
        bool _stereo = false;       // stereo pilot found
        uint8_t _blend = 0;         // stereo blend in % (100 = full stereo)
        uint8_t _multipath = 0;     // multipath reception in %
        int8_t _freqOffset = 0;     // offset of the station in kHz
        uint16_t _antCap = 0;       // AM: antenna tuning capacitor as reported by the chip

        uint16_t _volume = 63;

        // Seek works as a scan: the chip searches the next station, the tuner
        // stays there for a while and then lets the chip search on.
        Seek _seekmode = Seek::Off;
        bool _seekSearching = false;        // the chip is searching right now
        bool _seekHolding = false;          // staying on a found station
        unsigned long _seekPollTimer = 0;
        unsigned long _seekSearchSince = 0;
        unsigned long _seekHoldSince = 0;
        uint8_t _seekSpacing = 10;          // channel raster of the search

        uint8_t _current_station_preset = 0;
        uint16_t _station_presets[Config::PRESET_COUNT] = {0};

        int8_t _currentBand = -1;               // -1: no band selected yet
        uint8_t _requestedBand = DefaultBand;
        uint8_t _smallstep = 10;
        uint8_t _step = 50;

        // The button of the dial changes between its two steps. The coarse
        // one is the channel raster, the fine one the smallest step of the
        // chip: 10 kHz on FM, 1 kHz on AM.
        static const uint8_t FmFineStep = 1;
        uint8_t _dialCoarseStep = 10;
        uint8_t _dialFineStep = 1;
        bool _dialFine = false;

        unsigned long _lastSignalUpdate = 0;
        unsigned long _lastMQTTUpdate = 0;

        String RDSMessage;
        String RDSStationName;
        String RDSTime;
        uint16_t _rdsPi = 0;                // programme identification, 0 = unknown
        uint8_t _rdsPty = 0;                // programme type, 0 = unknown
        int64_t _rdsUtc = 0;                // clock time sent by the station
        bool _rdsUtcPending = false;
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
            // The step is the channel raster of the band: 9 kHz on LW and MW,
            // 5 kHz on SW. The AGC stays on (disableAgc 0), without it strong
            // stations overdrive the receiver.
            // The limits follow the data sheet of the Si4735-B20: LW 153-279 kHz,
            // MW 520-1710 kHz, SW 2.3-21.85 MHz. LW and MW start on the 9 kHz
            // raster (153 = 17 x 9, 522 = 58 x 9, 1710 = 190 x 9).
            {"LW", LW_BAND_TYPE, 153, 279, 153, 2, 4, 0, 0, 0, 32, 0},
            {"MW", MW_BAND_TYPE, 522, 1710, 783, 2, 4, 0, 0, 0, 32, 0},
            {"SW1", SW_BAND_TYPE, 4000, 5500, 4885, 1, 4, 0, 0, 0, 32, 0},
            {"SW2", SW_BAND_TYPE, 5500, 6500, 6000, 1, 4, 0, 0, 0, 32, 0},
            {"SW3", SW_BAND_TYPE, 7200, 8000, 7200, 1, 4, 0, 0, 0, 40, 0},
            {"UKW", FM_BAND_TYPE, 8790, 10800, 10390, 0, 0, 1, 0, 0, 0, 0},
            {"ALL", SW_BAND_TYPE, 153, 21850, 15000, 1, 4, 0, 0, 0, 48, 0} // All band. LW, MW and SW (from 153 kHz to 21.85 MHz)
        };

        bool bandValid() const { return _currentBand >= 0 && _currentBand < BandCount; }

        void applyBand(uint8_t bandIdx);
        uint16_t setFrequency(int32_t freq);
        void step(int32_t delta);
        void startSeek(Seek direction);
        void seekNext(unsigned long now);
        void stopSeek();
        void seekLoop(unsigned long now);
        void powerDown();
        void clearRDS();
        void checkRDS();
        void readSignal();
        void updateMeters();
        void setDialRange();

        void SaveCurrentChannel(uint8_t preset);
        void SavePresets();
        void LoadPresets();

        // The bands with a button on the radio (everything but "ALL")
        static const uint8_t EditableBands = 6;
        uint32_t _presetsVersion = 0;   // changes whenever a preset changes
        void readBandPresets(uint8_t bandIdx, uint16_t out[Config::PRESET_COUNT], uint8_t *lastPreset);
        bool writeBandPresets(uint8_t bandIdx, const uint16_t list[Config::PRESET_COUNT], int lastPreset);

        // Band scan: goes through the whole band once and collects every
        // station the chip finds. The result is the catalogue of the band.
        enum class Scan : uint8_t { Off, Searching, Listening };

        static const uint8_t CatalogMax = 60;
        // Stay on a found station: AM, FM without RDS, FM at most
        static const unsigned long ScanListenAmMs = 1500UL;
        static const unsigned long ScanListenNoRdsMs = 4000UL;
        static const unsigned long ScanListenMaxMs = 12000UL;
        // The RDS station name counts once all of its parts have arrived and
        // it has not changed for this long
        static const unsigned long ScanNameSettleMs = 1000UL;

        // What counts as a station (dBuV, dB), for the search of the chip
        // and for the band scan. Measured here on FM: empty channels have up
        // to 5 dBuV and 0 dB, the weakest station worth listening to 20 dBuV
        // and 16 dB. The chip's defaults (20 and 3) miss stations right at
        // 20 dBuV. A station 50 kHz beside the channel shows an offset of
        // 40 kHz and more.
        static const uint8_t FmSeekRssi = 10;
        static const uint8_t FmSeekSnr = 6;
        static const int8_t FmSeekMaxOffset = 25;
        // AM: the defaults of the chip, not measured
        static const uint8_t AmSeekRssi = 25;
        static const uint8_t AmSeekSnr = 5;
        // After tuning to a channel the measurement needs this long
        static const unsigned long ScanSettleFmMs = 100UL;
        static const unsigned long ScanSettleAmMs = 150UL;
        unsigned long _scanStepAt = 0;

        Scan _scan = Scan::Off;
        ScanEnd _scanResult = ScanEnd::None;
        ScanEnd _scanStopAs = ScanEnd::Interrupted;     // what stopSeek() ends a scan with
        int8_t _scanBand = -1;
        uint16_t _scanReturnFreq = 0;
        std::vector<RadioLogic::CatalogEntry> _scanEntries;
        unsigned long _scanListenSince = 0;
        unsigned long _scanNameSince = 0;
        String _scanName;
        bool _scanRdsSeen = false;

        // Catalogues of the bands, read from flash when first needed
        std::vector<RadioLogic::CatalogEntry> _catalog[EditableBands];
        uint32_t _catalogTime[EditableBands] = {0};
        bool _catalogLoaded[EditableBands] = {false};

        void scanStep(uint16_t frequency);
        void scanNext();
        void scanLoop(unsigned long now);
        void finishScan(ScanEnd result);
        void loadCatalog(uint8_t bandIdx);
        bool storeCatalog(uint8_t bandIdx);
        static void catalogJson(JsonArray out, const std::vector<RadioLogic::CatalogEntry> &entries);

    public:
        FMTuner4735();

        // Starts a scan of the current band. False if the tuner is not playing.
        bool StartScan();
        // Ends a running scan on request of the web page
        void CancelScan();
        bool Scanning() const { return _scan != Scan::Off; }
        // How the last scan ended, None while one is running or before the first
        ScanEnd LastScanEnd() const { return _scanResult; }
        // State and finds of the running scan, for the web page
        void ScanJson(JsonObject out);

        // Station presets of all bands, as edited on the web page.
        // Frequencies are in the unit of the band (FM: 10 kHz, AM: kHz), 0 = not used.
        void StationsJson(JsonArray out);
        // Index of a band by its name ("LW" ... "UKW"), -1 if there is none
        int BandIndex(const String &bandName) const;
        // Replaces the presets of a band. Nothing changes unless every entry is valid.
        bool SetBandPresets(const String &bandName, const uint16_t list[Config::PRESET_COUNT]);
        uint32_t PresetsVersion() const { return _presetsVersion; }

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

        // Clock time (UTC) sent by the current FM station via RDS. True once
        // for every time signal received, which stations send every minute.
        bool TakeRdsTime(time_t &utc);
};

#endif
