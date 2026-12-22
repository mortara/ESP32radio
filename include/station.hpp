#include <Arduino.h>

#ifndef STATION_H
#define STATION_H

// An internet radio station
struct Station
{
    String name;
    String url;

    // Without blanks around name and address
    Station Trimmed() const;

    // Name and address can be stored and played
    bool Valid() const;
};

#endif
