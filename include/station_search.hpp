// Station search of the internet radio: a filter (country and category), the
// page of stations it gives and the station chosen from it. Only used from the
// main loop task, the lists are downloaded by the network task.

#ifndef STATION_SEARCH_H
#define STATION_SEARCH_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <functional>
#include <memory>
#include <vector>
#include <radio_logic.h>
#include "station.hpp"

class StationSearch
{
    public:
        // onNewList is called whenever another list has arrived
        explicit StationSearch(std::function<void()> onNewList) : _onNewList(onNewList) {}

        bool On() const { return _on; }
        void Enter();
        void Leave();

        // Downloads a new list and changes the station when it is time to
        void Loop(unsigned long now);
        // Forgets whatever was about to happen
        void CancelPending();

        // Step through the filters, +1 or -1
        void StepCountry(int direction);
        void StepCategory(int direction);

        // Choose by name. Unknown names are ignored.
        void SelectCountry(const String &country);
        void SelectCategory(const String &category);
        void SelectStation(const String &name);

        // Next and previous station, across the pages of the list
        void Next();
        void Previous();

        // The chosen station, nullptr if there is none
        const Station *Selected() const;
        // True once when the chosen station should be played: a moment after it
        // was chosen, so that nothing plays while stepping through the list
        bool TakeSelection(unsigned long now);
        void CancelSelection() { _switchTimer.Cancel(); }

        // A list is on its way
        bool Loading() const { return _loading || _requestTimer.Pending(); }

        const String &Country() const { return _countries[_country]; }
        const String &Category() const { return _categories[_category]; }
        const std::vector<String> &Countries() const { return _countries; }
        const std::vector<String> &Categories() const { return _categories; }
        const std::vector<Station> &Stations() const { return _stations; }

        // What the clock display shows during the search
        String DisplayText() const;
        void WebState(JsonObject out) const;

    private:
        static const uint8_t StationsPerPage = 10;
        // The filter has to be at rest for this long, so that stepping through
        // several categories causes only one download
        static const uint32_t RequestDelayMs = 1500;
        static const uint32_t SwitchDelayMs = 1500;
        // An answer that takes longer got lost (queue full)
        static const unsigned long AnswerTimeoutMs = 30000UL;

        enum class Select : uint8_t { First, Last };

        // A download: which page, and what to do with it
        struct Request
        {
            uint32_t serial;
            int page;
            Select select;
            bool playOnArrival;
        };

        std::function<void()> _onNewList;
        bool _on = false;

        // The first entry of both means "no filter"
        const std::vector<String> _countries = {"ALL", "DE", "US", "FR", "GB", "IT", "CA", "JP", "SE", "IE"};
        const std::vector<String> _categories = {"ALL", "pop", "music", "news", "rock", "classical", "talk", "hits", "radio"};
        int _country = 0;
        int _category = 0;

        std::vector<Station> _stations;     // the current page
        int _page = 0;
        int _index = 0;

        RadioLogic::OneShotTimer _requestTimer;
        RadioLogic::OneShotTimer _switchTimer;
        bool _loading = false;
        unsigned long _loadingSince = 0;
        uint32_t _serial = 0;               // of the last request

        void scheduleRequest(uint32_t delayMs);
        void requestPage(int page, Select select, bool playOnArrival);
        void onAnswer(const Request &request, bool ok, std::vector<Station> &stations);
        void select(int index, uint32_t delayMs);
        bool canStep();
};

#endif
