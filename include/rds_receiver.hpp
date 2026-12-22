// What the current FM station tells about itself via RDS.

#ifndef RDS_RECEIVER_H
#define RDS_RECEIVER_H

#include <Arduino.h>
#include "si4735chip.hpp"

class RdsReceiver
{
    public:
        explicit RdsReceiver(Si4735Chip &chip) : _chip(chip) {}

        // Forgets everything, for a new station
        void Clear();
        // The same, and gives the new station a moment before the next Poll()
        void Restart(unsigned long now);

        // Call regularly while an FM station is tuned
        void Poll(unsigned long now);

        const String &Message() const { return _message; }
        const String &StationName() const { return _stationName; }
        const String &Time() const { return _time; }
        uint16_t ProgrammeId() const { return _programmeId; }           // 0 = unknown
        uint8_t ProgrammeType() const { return _programmeType; }        // 0 = unknown
        const char *ProgrammeTypeName() const;

        // Clock time (UTC) sent by the station. True once for every time
        // signal received, which stations send every minute.
        bool TakeUtc(time_t &utc);

    private:
        static const unsigned long PollIntervalMs = 50UL;

        Si4735Chip &_chip;

        String _message;
        String _stationName;
        String _time;
        uint16_t _programmeId = 0;
        uint8_t _programmeType = 0;
        int64_t _utc = 0;
        bool _utcPending = false;
        unsigned long _lastPoll = 0;
};

#endif
