#include "band_scanner.hpp"
#include "pmCommonLib.hpp"
#include <algorithm>

void BandScanner::enter(State state, unsigned long now)
{
    _state = state;
    _stateSince = now;
}

void BandScanner::Start()
{
    const Band &band = _receiver.CurrentBand();
    pmLogging.LogLn("Band scan of " + String(band.name) + " started");

    _bandIndex = _receiver.BandIndex();
    _returnFrequency = _receiver.Frequency();
    _found.clear();
    _lastEnd = End::None;
    _version++;

    // Channel by channel from the lower end of the band. Quiet in between,
    // every channel would be a burst of noise.
    _receiver.Mute(true);
    tuneTo(RadioLogic::SnapToRaster(band.minimum, band.raster, band.minimum, band.maximum));
}

void BandScanner::Stop(End reason)
{
    if(!Running())
        return;

    _state = State::Off;

    // Only a complete scan replaces the catalogue of the band. It stays usable
    // until the next restart even if it could not be stored.
    if(reason == End::Done && !storeCatalog())
        reason = End::NotSaved;

    pmLogging.LogLn("Band scan ended (" + String((int)reason) + "), " + String(_found.size()) + " stations");

    _found.clear();
    _lastEnd = reason;
    _version++;

    // Back to where the radio was
    _receiver.TuneQuietly(_returnFrequency);
    _rds.Restart(millis());
    _receiver.Mute(false);
}

bool BandScanner::storeCatalog()
{
    // Without a valid clock the catalogue has no date
    time_t now = time(nullptr);

    BandCatalog &catalog = _catalogs[_bandIndex];
    catalog.stations = _found;
    catalog.time = RadioLogic::PlausibleTime(now) ? (uint32_t)now : 0;
    _catalogLoaded[_bandIndex] = true;

    return TunerStore::SaveCatalog(TunerBands::Get(_bandIndex), catalog);
}

const BandCatalog &BandScanner::Catalog(uint8_t bandIndex)
{
    if(!_catalogLoaded[bandIndex])
    {
        _catalogLoaded[bandIndex] = true;
        _catalogs[bandIndex] = TunerStore::LoadCatalog(TunerBands::Get(bandIndex));
    }

    return _catalogs[bandIndex];
}

// Loop() measures the channel once the chip has settled
void BandScanner::tuneTo(uint16_t frequency)
{
    _receiver.TuneQuietly(frequency);
    enter(State::Searching, millis());
}

// On to the next channel of the raster, or the end of the band
void BandScanner::nextChannel()
{
    const Band &band = _receiver.CurrentBand();
    uint32_t next = (uint32_t)_receiver.Frequency() + band.raster;

    if(next > band.maximum || _found.size() >= BandCatalog::MaxStations)
        Stop(End::Done);
    else
        tuneTo((uint16_t)next);
}

// The scan measures every channel itself. The search of the chip is faster,
// but it skipped different stations on every run, strong ones included.
void BandScanner::Loop(unsigned long now)
{
    if(_state == State::Searching)
        measureChannel(now);
    else if(_state == State::Listening)
        listen(now);
}

void BandScanner::measureChannel(unsigned long now)
{
    if(now - _stateSince < (_receiver.CurrentBand().IsFm() ? SettleFmMs : SettleAmMs))
        return;

    _receiver.MeasureSignal(now);

    // A station next to the channel also has level, but is off centre
    if(_receiver.HasStation() && _receiver.StationCentred() && betterThanNeighbour())
        startListening(now);
    else
        nextChannel();
}

// A strong station is also heard on the channel beside it: the better one of
// two neighbours is the station. Takes the old one out of the list if it loses.
bool BandScanner::betterThanNeighbour()
{
    if(_found.empty())
        return true;

    const RadioLogic::CatalogEntry &last = _found.back();
    if((uint32_t)last.freq + _receiver.CurrentBand().raster != _receiver.Frequency())
        return true;

    if(_receiver.GetSignal().snr <= last.snr)
        return false;

    _found.pop_back();
    _version++;
    return true;
}

// Stay for a moment: FM stations send their name
void BandScanner::startListening(unsigned long now)
{
    _rds.Restart(now);
    _receiver.Chip().ForgetStationName();
    _receiver.Mute(false);

    _name = "";
    _nameSince = now;
    _rdsSeen = false;
    enter(State::Listening, now);
}

void BandScanner::listen(unsigned long now)
{
    unsigned long listened = now - _stateSince;

    if(_receiver.CurrentBand().IsFm())
    {
        if(!nameComplete(now, listened) && listened < (_rdsSeen ? ListenMaxMs : ListenNoRdsMs))
            return;

        // Half a name is worse than none
        if(!_receiver.Chip().StationNameComplete())
            _name = "";
    }
    else if(listened < ListenAmMs)
    {
        return;
    }

    // A burst of noise can pass the first measurement. What is not a
    // station any more after listening does not go into the catalogue.
    _receiver.MeasureSignal(now);
    if(_receiver.HasStation())
        addStation();

    _receiver.Mute(true);
    nextChannel();
}

// Follows the name the station sends. True once it is there and stays the same.
bool BandScanner::nameComplete(unsigned long now, unsigned long listened)
{
    if(_rds.StationName() != _name)
    {
        _name = _rds.StationName();
        _nameSince = now;
    }

    // Does the station send RDS at all?
    if(listened > RdsStatusValidMs && _receiver.Chip().getRdsSync())
        _rdsSeen = true;

    return _receiver.Chip().StationNameComplete() && _name.length() > 0 && now - _nameSince >= NameSettleMs;
}

void BandScanner::addStation()
{
    const TunerReceiver::Signal &signal = _receiver.GetSignal();

    RadioLogic::CatalogEntry entry = {};
    entry.freq = _receiver.Frequency();
    entry.rssi = signal.rssi;
    entry.snr = signal.snr;
    memcpy(entry.name, _name.c_str(), std::min<size_t>(_name.length(), sizeof(entry.name)));

    _found.push_back(entry);
    _version++;

    pmLogging.LogLn("Band scan: " + String(entry.freq) + " RSSI: " + String(entry.rssi) + " SNR: " + String(entry.snr) + " " + _name);
}

// One station is [frequency, RSSI, SNR, name]
void BandScanner::StationsJson(JsonArray out, const std::vector<RadioLogic::CatalogEntry> &stations)
{
    for(const RadioLogic::CatalogEntry &entry : stations)
    {
        char name[17];
        RadioLogic::RdsNameToUtf8(entry.name, sizeof(entry.name), name, sizeof(name));

        JsonArray station = out.add<JsonArray>();
        station.add(entry.freq);
        station.add(entry.rssi);
        station.add(entry.snr);
        station.add(String(name));
    }
}

void BandScanner::Json(JsonObject out) const
{
    // In the order of End. For the page an interrupted scan was cancelled.
    static const char *const ends[] = {"idle", "done", "cancelled", "cancelled", "failed", "nosave"};

    out["band"] = _bandIndex >= 0 ? TunerBands::Get(_bandIndex).name : "";
    out["state"] = Running() ? "running" : ends[(uint8_t)_lastEnd];

    StationsJson(out["stations"].to<JsonArray>(), _found);
}
