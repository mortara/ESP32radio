#include "station_seeker.hpp"
#include "pmCommonLib.hpp"

void StationSeeker::enter(State state, unsigned long now)
{
    _state = state;
    _stateSince = now;
}

void StationSeeker::Start(bool up, unsigned long now)
{
    pmLogging.LogLn(up ? "Start seek up" : "Start seek down");

    _up = up;
    searchNext(now);
}

void StationSeeker::Stop()
{
    if(Searching())
        _receiver.CancelSearch();

    _state = State::Off;
}

void StationSeeker::searchNext(unsigned long now)
{
    _receiver.StartSearch(_up);
    enter(State::Searching, now);
    _lastPoll = now;
}

void StationSeeker::Loop(unsigned long now)
{
    if(!Active() || now - _lastPoll < PollMs)
        return;
    _lastPoll = now;

    if(Searching())
        followSearch(now);
    else if(now - _stateSince >= HoldMs)
        searchNext(now);
}

void StationSeeker::followSearch(unsigned long now)
{
    switch(_receiver.PollSearch())
    {
        case TunerReceiver::Search::Running:
            if(now - _stateSince > TimeoutMs)
            {
                pmLogging.LogLn("Seek: gave up");
                Stop();
            }
            break;

        case TunerReceiver::Search::NothingFound:
            pmLogging.LogLn("Seek: no station found");
            _state = State::Off;
            break;

        case TunerReceiver::Search::Found:
        {
            _receiver.MeasureSignal(now);
            const TunerReceiver::Signal &signal = _receiver.GetSignal();
            pmLogging.LogLn("Seek: station at " + String(_receiver.Frequency()) + " RSSI: " + String(signal.rssi) + " SNR: " + String(signal.snr));

            enter(State::Holding, now);
            break;
        }
    }
}
