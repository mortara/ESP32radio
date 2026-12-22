// Seek of the tuner. It works as a scan: the chip searches the next station,
// the tuner stays there for a while, then the chip searches on.

#ifndef STATION_SEEKER_H
#define STATION_SEEKER_H

#include <Arduino.h>
#include "tuner_receiver.hpp"

class StationSeeker
{
    public:
        explicit StationSeeker(TunerReceiver &receiver) : _receiver(receiver) {}

        void Start(bool up, unsigned long now);
        // Ends the seek and stays on the current frequency
        void Stop();
        void Loop(unsigned long now);

        bool Active() const { return _state != State::Off; }
        // The chip is searching right now, it is only to be asked for the
        // state of the search
        bool Searching() const { return _state == State::Searching; }
        // 1 = up, -1 = down, 0 = off
        int Direction() const { return Active() ? (_up ? 1 : -1) : 0; }

    private:
        enum class State : uint8_t { Off, Searching, Holding };

        // Stay on a found station this long, then continue
        static const unsigned long HoldMs = 6000UL;
        // How often the state is looked at
        static const unsigned long PollMs = 100UL;
        // A search that takes longer than this is given up
        static const unsigned long TimeoutMs = 90000UL;

        TunerReceiver &_receiver;
        State _state = State::Off;
        bool _up = true;
        unsigned long _stateSince = 0;
        unsigned long _lastPoll = 0;

        void enter(State state, unsigned long now);
        void searchNext(unsigned long now);
        void followSearch(unsigned long now);
};

#endif
