#include "rds_receiver.hpp"
#include <radio_logic.h>

// Takes over a text of the chip, which may be only a part of the one before
static void updateText(String &text, const char *received)
{
    if(received == nullptr)
        return;

    String update = received;
    update.trim();

    if(update.length() == 0)
        return;

    bool partOfOld = update.length() <= text.length() && (text.startsWith(update) || text.endsWith(update));
    if(!partOfOld)
        text = update;
}

void RdsReceiver::Clear()
{
    _message.clear();
    _stationName.clear();
    _time.clear();
    _programmeId = 0;
    _programmeType = 0;
    _utcPending = false;
}

void RdsReceiver::Restart(unsigned long now)
{
    Clear();
    _lastPoll = now;
}

void RdsReceiver::Poll(unsigned long now)
{
    if(now - _lastPoll <= PollIntervalMs)
        return;
    _lastPoll = now;

    _chip.getRdsStatus();
    if(!_chip.getRdsReceived() || !_chip.getRdsSync() || !_chip.getRdsSyncFound())
        return;

    updateText(_message, _chip.getRdsText2A());
    updateText(_stationName, _chip.getRdsText0A());
    updateText(_time, _chip.getRdsTime());

    // Every group carries the station's identification and programme type
    _programmeId = _chip.RdsBlockA();
    _programmeType = _chip.getRdsProgramType();

    // Clock time, sent once a minute. Some stations have a wrong clock.
    int64_t utc;
    if(RadioLogic::RdsClockTimeToUtc(_chip.RdsBlockB(), _chip.RdsBlockC(), _chip.RdsBlockD(), utc) && RadioLogic::PlausibleTime(utc))
    {
        _utc = utc;
        _utcPending = true;
    }
}

bool RdsReceiver::TakeUtc(time_t &utc)
{
    if(!_utcPending)
        return false;

    _utcPending = false;
    utc = (time_t)_utc;
    return true;
}

// As used in Europe
const char *RdsReceiver::ProgrammeTypeName() const
{
    static const char *const names[32] = {
        "", "Nachrichten", "Aktuelles", "Information", "Sport", "Bildung", "Hörspiel", "Kultur",
        "Wissenschaft", "Unterhaltung", "Pop", "Rock", "Easy Listening", "Leichte Klassik", "Klassik", "Andere Musik",
        "Wetter", "Wirtschaft", "Kinder", "Soziales", "Religion", "Anrufsendung", "Reise", "Freizeit",
        "Jazz", "Country", "Landesmusik", "Oldies", "Folk", "Dokumentation", "Alarmtest", "Alarm"};

    return names[_programmeType & 0x1F];
}
