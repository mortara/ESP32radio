#include <Arduino.h>
#include "band_scanner.hpp"
#include "mqtt_state.hpp"
#include "pins.h"
#include "player.hpp"
#include "rds_receiver.hpp"
#include "station_seeker.hpp"
#include "tuner_receiver.hpp"
#include "tuner_store.hpp"
#include "tuning_dial.hpp"

#ifndef FMTUNER4735_H
#define FMTUNER4735_H

// Si4735 tuner for LW, MW, SW and FM as an audio source of the radio: presets,
// keys, dial, displays and Home Assistant. Only used from the main loop task.
//
//   TunerReceiver   the chip: band, frequency, signal
//   RdsReceiver     what an FM station tells about itself
//   StationSeeker   seek up / down
//   BandScanner     scan of a whole band, with its catalogue
//   TuningDial      the rotary encoder
//   TunerStore      presets and catalogues in flash
class FMTuner4735 : public Player
{
    private:
        TunerReceiver _receiver;
        RdsReceiver _rds{_receiver.Chip()};
        StationSeeker _seeker{_receiver};
        BandScanner _scanner{_receiver, _rds};
        TuningDial _dial;

        bool _active = false;       // tuner chip found
        bool _running = false;      // tuner is the current audio source

        uint8_t _requestedBand = TunerBands::Default;

        // Of the current band
        BandPresets _presets;
        uint32_t _presetsVersion = 0;   // changes whenever a preset changes

        // Page of the clock display: signal, RDS text, then the pages of the menu
        static const unsigned long DisplayPageMs = 15000UL;
        uint8_t _displayPage = 0;
        unsigned long _displayPageSince = 0;

        static const unsigned long MqttIntervalMs = 5000UL;
        unsigned long _lastMQTTUpdate = 0;
        MqttEntities _mqtt;
        static bool setupMQTT();
        void sendMQTTState();

        bool playing() const { return _active && _running && _receiver.HasBand(); }
        bool isFm() const { return _receiver.HasBand() && _receiver.CurrentBand().IsFm(); }

        void applyBand(uint8_t bandIndex);
        void step(int32_t delta);
        void startSeek(bool up);
        void stopSeek(BandScanner::End scanEnd = BandScanner::End::Interrupted);
        void changeVolume(bool louder);

        void turnDisplayPage(unsigned long now);
        void updateMqtt(unsigned long now);
        bool pollDial(unsigned long now);
        void onNewFrequency(unsigned long now);

        void saveCurrentChannel(uint8_t preset);
        void savePresets();
        void replaceCurrentPresets(const BandPresets &presets);

        String receptionText() const;
        void logRds() const;
        void antennaState(JsonObject out) const;

    public:
        FMTuner4735();

        // Starts a scan of the current band. False if the tuner is not playing.
        bool StartScan();
        // Ends a running scan on request of the web page
        void CancelScan();
        const BandScanner &Scanner() const { return _scanner; }

        // Station presets and catalogues of all bands, for the web page.
        // Frequencies are in the unit of the band (FM: 10 kHz, AM: kHz), 0 = not used.
        void StationsJson(JsonArray out);
        // Replaces the presets of a band. Nothing changes unless every entry is valid.
        bool SetBandPresets(const String &bandName, const uint16_t list[Config::PRESET_COUNT]);
        // Changes whenever presets, catalogues or the running scan change
        uint32_t PresetsVersion() const { return _presetsVersion + _scanner.Version(); }

        // Band (0 = LW ... 5 = UKW) to use. Takes effect immediately when the
        // tuner is running, otherwise at the next Start().
        void SelectBand(uint8_t band);

        uint8_t Start() override;
        void Stop() override;
        void Loop() override;
        void HandleCommand(Command cmd) override;
        void SwitchPreset(uint8_t num) override;
        bool HasPresets() const override { return true; }
        uint8_t CurrentPreset() const override { return _presets.last; }
        String GetFreqDisplayText() override;
        String GetClockDisplayText() override;
        // The narrow font of the frequencies has digits only
        uint8_t FreqDisplayFont() override { return _active ? 1 : 0; }
        void DisplayInfo() override;
        void WebState(JsonObject out) override;

        // Tunes to a frequency of the current band (FM: 10 kHz units, AM: kHz)
        void TuneTo(uint16_t frequency);

        // Clock time (UTC) sent by the current FM station via RDS. True once
        // for every time signal received, which stations send every minute.
        bool TakeRdsTime(time_t &utc) { return _rds.TakeUtc(utc); }
};

#endif
