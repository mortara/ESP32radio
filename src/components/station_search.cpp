#include "station_search.hpp"
#include "pmCommonLib.hpp"
#include "station_directory.hpp"
#include "taskqueue.hpp"

namespace
{
    // Position of a name in a list, -1 if it is not there
    int indexOf(const std::vector<String> &names, const String &name)
    {
        for(size_t i = 0; i < names.size(); i++)
        {
            if(names[i] == name)
                return (int)i;
        }

        return -1;
    }

    void copyNames(JsonArray out, const std::vector<String> &names)
    {
        for(const String &name : names)
            out.add(name);
    }
}

// ---------------------------------------------------------------------------
// On, off, main loop
// ---------------------------------------------------------------------------

void StationSearch::Enter()
{
    if(_on)
        return;

    pmLogging.LogLn("Station search on");
    _on = true;

    if(_stations.empty() && !_loading)
        scheduleRequest(0);
}

void StationSearch::Leave()
{
    if(!_on)
        return;

    pmLogging.LogLn("Station search off");
    _on = false;
    CancelPending();
}

void StationSearch::CancelPending()
{
    _requestTimer.Cancel();
    _switchTimer.Cancel();
}

void StationSearch::Loop(unsigned long now)
{
    if(_requestTimer.Take(now))
        requestPage(0, Select::First, false);

    if(_loading && now - _loadingSince > AnswerTimeoutMs)
        _loading = false;
}

// ---------------------------------------------------------------------------
// Filter
// ---------------------------------------------------------------------------

void StationSearch::StepCountry(int direction)
{
    Enter();
    _country = RadioLogic::WrapIndex(_country + direction, (int)_countries.size());
    pmLogging.LogLn("Country: " + Country());
    scheduleRequest(RequestDelayMs);
}

void StationSearch::StepCategory(int direction)
{
    Enter();
    _category = RadioLogic::WrapIndex(_category + direction, (int)_categories.size());
    pmLogging.LogLn("Category: " + Category());
    scheduleRequest(RequestDelayMs);
}

void StationSearch::SelectCountry(const String &country)
{
    int index = indexOf(_countries, country);
    if(index < 0)
        return;

    _country = index;
    scheduleRequest(0);
}

void StationSearch::SelectCategory(const String &category)
{
    int index = indexOf(_categories, category);
    if(index < 0)
        return;

    _category = index;
    scheduleRequest(0);
}

// ---------------------------------------------------------------------------
// Station
// ---------------------------------------------------------------------------

const Station *StationSearch::Selected() const
{
    return _index >= 0 && _index < (int)_stations.size() ? &_stations[_index] : nullptr;
}

bool StationSearch::TakeSelection(unsigned long now)
{
    return _switchTimer.Take(now) && Selected() != nullptr;
}

void StationSearch::select(int index, uint32_t delayMs)
{
    _index = index;
    _switchTimer.Schedule(millis(), delayMs);
}

void StationSearch::SelectStation(const String &name)
{
    for(size_t i = 0; i < _stations.size(); i++)
    {
        if(_stations[i].name == name)
        {
            select((int)i, 0);
            return;
        }
    }
}

// Not while waiting for a list
bool StationSearch::canStep()
{
    return !Loading() && !_stations.empty();
}

void StationSearch::Next()
{
    Enter();
    if(!canStep())
        return;

    if(_index + 1 < (int)_stations.size())
        select(_index + 1, SwitchDelayMs);
    else
        requestPage(_page + 1, Select::First, true);
}

void StationSearch::Previous()
{
    Enter();
    if(!canStep())
        return;

    if(_index > 0)
        select(_index - 1, SwitchDelayMs);
    else if(_page > 0)
        requestPage(_page - 1, Select::Last, true);
    else
        select((int)_stations.size() - 1, SwitchDelayMs);
}

// ---------------------------------------------------------------------------
// List
// ---------------------------------------------------------------------------

void StationSearch::scheduleRequest(uint32_t delayMs)
{
    _page = 0;
    _requestTimer.Schedule(millis(), delayMs);
}

void StationSearch::requestPage(int page, Select select, bool playOnArrival)
{
    _requestTimer.Cancel();

    String url = StationDirectory::SearchUrl(_country > 0 ? Country() : String(), _category > 0 ? Category() : String(), page, StationsPerPage);
    Request request = {++_serial, page, select, playOnArrival};

    _loadingSince = millis();

    // The download runs in the network task, the result comes back to the main loop
    _loading = NetQueue.Post([this, url, request]() {
        std::shared_ptr<std::vector<Station>> stations = std::make_shared<std::vector<Station>>();
        bool ok = StationDirectory::Fetch(url, *stations);

        UiQueue.Post([this, request, ok, stations]() { onAnswer(request, ok, *stations); });
    });
}

void StationSearch::onAnswer(const Request &request, bool ok, std::vector<Station> &stations)
{
    // An answer to an outdated request
    if(request.serial != _serial)
        return;

    _loading = false;

    if(!ok)
    {
        pmLogging.LogLn("Could not load the station list");
        return;
    }

    pmLogging.LogLn("Station list page " + String(request.page) + ": " + String(stations.size()) + " stations");

    if(stations.empty() && request.page > 0)
    {
        // Past the last page: start over
        requestPage(0, Select::First, request.playOnArrival);
        return;
    }

    _stations = std::move(stations);
    _page = request.page;
    _index = (request.select == Select::Last && !_stations.empty()) ? (int)_stations.size() - 1 : 0;

    // Arriving on a new page by "next/previous station" plays right away
    if(request.playOnArrival && _on && Selected() != nullptr)
        _switchTimer.Schedule(millis(), SwitchDelayMs);

    _onNewList();
}

// ---------------------------------------------------------------------------
// Displays
// ---------------------------------------------------------------------------

String StationSearch::DisplayText() const
{
    String filter = Country() + "-" + Category();

    if(Loading())
        return filter + " ...";

    if(const Station *station = Selected())
        return String(_page * StationsPerPage + _index + 1) + " " + station->name;

    return filter + ": none";
}

void StationSearch::WebState(JsonObject out) const
{
    out["on"] = _on;
    out["loading"] = Loading();
    out["country"] = Country();
    out["category"] = Category();
    out["page"] = _page;
    out["index"] = _index;

    copyNames(out["countries"].to<JsonArray>(), _countries);
    copyNames(out["categories"].to<JsonArray>(), _categories);

    JsonArray stations = out["stations"].to<JsonArray>();
    for(const Station &station : _stations)
        stations.add(station.name);
}
