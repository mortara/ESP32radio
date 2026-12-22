#include "station.hpp"
#include <radio_logic.h>

Station Station::Trimmed() const
{
    Station result = *this;
    result.name.trim();
    result.url.trim();
    return result;
}

bool Station::Valid() const
{
    return RadioLogic::ValidStationName(name.c_str()) && RadioLogic::ValidStreamUrl(url.c_str());
}
