// Looks up internet radio stations at radio-browser.info.

#ifndef STATION_DIRECTORY_H
#define STATION_DIRECTORY_H

#include <Arduino.h>
#include <vector>
#include "station.hpp"

namespace StationDirectory
{
    // Address of one page of the search result, the most popular stations
    // first. country is a two letter code; an empty filter means all.
    String SearchUrl(const String &country, const String &category, int page, int stationsPerPage);

    // Network task: downloads a page. Stations the radio cannot play are left
    // out. False if there was no usable answer.
    bool Fetch(const String &url, std::vector<Station> &out);
}

#endif
