// Band scan: goes through a whole band once, channel by channel, and collects
// every station it finds. A complete scan becomes the catalogue of the band.

#ifndef BAND_SCANNER_H
#define BAND_SCANNER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <radio_logic.h>
#include "rds_receiver.hpp"
#include "tuner_receiver.hpp"
#include "tuner_store.hpp"

class BandScanner
{
    public:
        // How a scan ended. Interrupted: by operating the radio.
        enum class End : uint8_t { None, Done, Cancelled, Interrupted, Failed, NotSaved };

        BandScanner(TunerReceiver &receiver, RdsReceiver &rds) : _receiver(receiver), _rds(rds) {}

        // Starts a scan of the band the receiver is on (one with a button)
        void Start();
        // Ends a running scan and goes back to where the radio was. To be
        // called before anything else changes the frequency or the band.
        void Stop(End reason);
        void Loop(unsigned long now);

        bool Running() const { return _state != State::Off; }
        // How the last scan ended, None while one is running or before the first
        End LastEnd() const { return _lastEnd; }

        // State and finds of the running scan, for the web page
        void Json(JsonObject out) const;

        // The catalogues of the bands with a button, read from flash when first needed
        const BandCatalog &Catalog(uint8_t bandIndex);

        // Changes whenever there is something new for the web page
        uint32_t Version() const { return _version; }

        static void StationsJson(JsonArray out, const std::vector<RadioLogic::CatalogEntry> &stations);

    private:
        enum class State : uint8_t { Off, Searching, Listening };

        // After tuning to a channel the measurement needs this long
        static const unsigned long SettleFmMs = 100UL;
        static const unsigned long SettleAmMs = 150UL;

        // Stay on a found station: AM, FM without RDS, FM at most
        static const unsigned long ListenAmMs = 1500UL;
        static const unsigned long ListenNoRdsMs = 4000UL;
        static const unsigned long ListenMaxMs = 12000UL;
        // The RDS status of the first moment may still be the one of the
        // station before
        static const unsigned long RdsStatusValidMs = 500UL;
        // The RDS station name counts once all of its parts have arrived and
        // it has not changed for this long
        static const unsigned long NameSettleMs = 1000UL;

        TunerReceiver &_receiver;
        RdsReceiver &_rds;

        State _state = State::Off;
        unsigned long _stateSince = 0;
        End _lastEnd = End::None;
        int8_t _bandIndex = -1;
        uint16_t _returnFrequency = 0;
        std::vector<RadioLogic::CatalogEntry> _found;
        uint32_t _version = 0;

        // The station that is being listened to
        String _name;
        unsigned long _nameSince = 0;
        bool _rdsSeen = false;

        BandCatalog _catalogs[TunerBands::WithButton];
        bool _catalogLoaded[TunerBands::WithButton] = {false};

        void enter(State state, unsigned long now);
        void tuneTo(uint16_t frequency);
        void nextChannel();
        void measureChannel(unsigned long now);
        bool betterThanNeighbour();
        void startListening(unsigned long now);
        void listen(unsigned long now);
        bool nameComplete(unsigned long now, unsigned long listened);
        void addStation();
        bool storeCatalog();
};

#endif
