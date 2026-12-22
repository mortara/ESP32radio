// The receiver: Si4735 chip, the band it is set to, the frequency it is on and
// what it reports about the signal. Knows nothing of presets, displays or keys.
// Only used from the main loop task.

#ifndef TUNER_RECEIVER_H
#define TUNER_RECEIVER_H

#include <Arduino.h>
#include "si4735chip.hpp"
#include "tuner_bands.hpp"

class TunerReceiver
{
    public:
        struct Signal
        {
            uint8_t rssi = 0;           // dBuV
            uint8_t snr = 0;            // dB

            // FM only
            bool stereo = false;        // stereo pilot found
            uint8_t blend = 0;          // stereo blend in % (100 = full stereo)
            uint8_t multipath = 0;      // multipath reception in %
            int8_t offset = 0;          // offset of the station in kHz

            uint16_t antennaCap = 0;    // AM: antenna tuning capacitor as reported by the chip
        };

        static constexpr uint8_t VolumeMax = 63;

        // Full scale of the signal meter (dBuV)
        static constexpr uint8_t SignalMeterMax = 80;

        // Tuning meter (FM only): the needle is at the end of the scale with
        // the station this far off (kHz)
        static constexpr int8_t TuningMeterMaxOffset = 60;

        // Looks for the chip and leaves it switched off. False if it is not there.
        bool Begin();
        const String &ChipInfo() const { return _chipInfo; }

        // Loses all settings, SelectBand() brings the chip back
        void PowerDown();

        // Sets the chip up for a band, index < TunerBands::Count. It is muted
        // afterwards and still has to be tuned.
        void SelectBand(uint8_t index);
        bool HasBand() const { return _bandIndex >= 0; }
        int8_t BandIndex() const { return _bandIndex; }     // -1: none yet
        const Band &CurrentBand() const { return TunerBands::Get((uint8_t)_bandIndex); }

        void Mute(bool mute) { _chip.setAudioMute(mute); }
        void ChangeVolume(bool louder);
        uint8_t Volume() const { return _volume; }

        uint16_t Frequency() const { return _frequency; }

        // Tunes to a frequency. Beyond the end of the band it goes on at the
        // other end.
        void Tune(int32_t frequency);

        // The same, but FrequencySettled() does not report it
        void TuneQuietly(int32_t frequency);

        // FrequencySettled() does not report the current frequency
        void AcceptFrequency() { _settledFrequency = _frequency; }

        // True once after the frequency has changed and then been at rest for
        // a moment
        bool FrequencySettled(unsigned long now);

        // Lets the chip search the next station. It judges a channel by signal
        // level, signal to noise ratio and frequency offset, and wraps around
        // at the end of the band.
        enum class Search : uint8_t { Running, Found, NothingFound };
        void StartSearch(bool up);
        // Follows the search on the dial. After Found or NothingFound it is over.
        Search PollSearch();
        // Stays where the search got to
        void CancelSearch();

        // Asks the chip about the signal and moves the meters
        void MeasureSignal(unsigned long now);
        // The same, if the last time was a while ago
        void RefreshSignal(unsigned long now);
        // No station any more: signal to the start, tuning to the middle
        void ClearSignal();
        const Signal &GetSignal() const { return _signal; }

        // Is there a station right now, by its level?
        bool HasStation() const;
        // Is it on this channel, or beside it?
        bool StationCentred() const;

        // For the RDS receiver
        Si4735Chip &Chip() { return _chip; }

    private:
        // With a crystal the oscillator needs this long after power up before
        // the first tune command (AN332)
        static constexpr uint16_t PowerUpDelayMs = 500;

        // How often level and offset are read for the meters
        static constexpr unsigned long SignalPollMs = 300UL;

        // The dial has been at rest for this long
        static constexpr unsigned long SettleMs = 500UL;

        // The tuning meter stays in the middle below this level (dBuV),
        // because noise has a random offset
        static constexpr uint8_t TuningMeterMinRssi = 12;

        // The scales printed on the frequency meter, where they differ from
        // the limits of the band (in kHz). FM: Meters::FREQUENCY_FM_SCALE
        static constexpr uint16_t DialLwMin = 150, DialLwMax = 350;
        static constexpr uint16_t DialMwMin = 540, DialMwMax = 1600;

        // What counts as a station (dBuV, dB), for the search of the chip
        // and for the band scan. Measured here on FM: empty channels have up
        // to 5 dBuV and 0 dB, the weakest station worth listening to 20 dBuV
        // and 16 dB. The chip's defaults (20 and 3) miss stations right at
        // 20 dBuV. A station 50 kHz beside the channel shows an offset of
        // 40 kHz and more.
        static constexpr uint8_t FmSeekRssi = 10;
        static constexpr uint8_t FmSeekSnr = 6;
        static constexpr int8_t FmSeekMaxOffset = 25;
        // AM: the defaults of the chip, not measured
        static constexpr uint8_t AmSeekRssi = 25;
        static constexpr uint8_t AmSeekSnr = 5;

        Si4735Chip _chip;
        String _chipInfo;                       // part number and firmware
        bool _chipOn = false;                   // powered up

        int8_t _bandIndex = -1;
        uint16_t _frequency = 0;
        uint16_t _settledFrequency = 0;
        unsigned long _frequencyChangedAt = 0;
        uint8_t _volume = VolumeMax;

        Signal _signal;
        unsigned long _lastSignalUpdate = 0;

        void setupFm(const Band &band);
        void setupAm(const Band &band);
        void setDialRange(const Band &band);
        void noteFrequency(uint16_t frequency);
        void readSignal();
        void updateMeters();
};

#endif
