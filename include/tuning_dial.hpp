// The dial of the tuner: the rotary encoder with its button, which changes
// between coarse and fine tuning.

#ifndef TUNING_DIAL_H
#define TUNING_DIAL_H

#include <Arduino.h>
#include "tuner_bands.hpp"

class TuningDial
{
    private:
        static const unsigned long PollIntervalMs = 100UL;

        // The coarse step is the channel raster, the fine one the smallest
        // step of the chip
        uint8_t _coarseStep = 10;
        bool _fine = false;

        unsigned long _lastRead = 0;
        int64_t _lastCount = 0;

        uint8_t step() const { return _fine ? TunerBands::FinestStep : _coarseStep; }

    public:
        // Ignores what happened to the dial until now
        void Reset();

        // FM starts coarse, on the 100 kHz raster of the stations. The AM
        // bands start fine.
        void SelectBand(const Band &band);

        // Call both regularly
        void PollButton();
        // Steps the dial has been turned since the last call, 0 if it was not
        int32_t TakeSteps(unsigned long now);

        // Where these steps lead from a frequency, maybe beyond the end of the
        // band. Coarse steps go from channel to channel, also after fine tuning
        // has left the raster.
        int32_t Target(uint16_t frequency, int32_t steps) const;
};

#endif
