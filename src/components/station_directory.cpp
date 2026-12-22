#include "station_directory.hpp"
#include "pmCommonLib.hpp"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>

namespace
{
    // Plain HTTP on purpose: saves the memory and time of a TLS handshake for
    // a public station directory. HTTP/1.0 makes the server answer unchunked,
    // so the JSON can be parsed straight from the socket.
    const char *const StationSearchUrl = "http://de1.api.radio-browser.info/json/stations/search";

    bool parseAnswer(Stream &answer, JsonDocument &doc)
    {
        // Only keep the fields that are needed, the full answer is large
        JsonDocument filter;
        filter[0]["name"] = true;
        filter[0]["url"] = true;
        filter[0]["url_resolved"] = true;
        filter[0]["hls"] = true;

        DeserializationError error = deserializeJson(doc, answer, DeserializationOption::Filter(filter));
        if(!error)
            return true;

        pmLogging.LogLn("[HTTP] invalid station list: " + String(error.c_str()));
        return false;
    }

    // False if it is nothing the radio can play
    bool readStation(JsonVariant item, Station &station)
    {
        station.name = item["name"] | "";
        station.name.trim();

        station.url = item["url_resolved"] | "";
        if(station.url.length() == 0)
            station.url = item["url"] | "";

        // HLS playlists cannot be played by the VS1053
        bool hls = (item["hls"] | 0) != 0 || station.url.indexOf(".m3u8") >= 0;

        return station.name.length() > 0 && station.url.startsWith("http") && !hls;
    }
}

namespace StationDirectory
{
    String SearchUrl(const String &country, const String &category, int page, int stationsPerPage)
    {
        String url = String(StationSearchUrl) + "?limit=" + String(stationsPerPage) + "&offset=" + String(page * stationsPerPage);

        if(country.length() > 0)
            url += "&countrycode=" + country;

        if(category.length() > 0)
            url += "&tagList=" + category;

        return url + "&hidebroken=true&order=clickcount&reverse=true";
    }

    bool Fetch(const String &url, std::vector<Station> &out)
    {
        pmLogging.LogLn("[HTTP] URL... : " + url);

        WiFiClient client;
        HTTPClient http;
        http.useHTTP10(true);
        http.setReuse(false);
        http.setConnectTimeout(5000);
        http.setTimeout(8000);
        http.setUserAgent("ESP32Radio/1.0");

        if(!http.begin(client, url))
            return false;

        int code = http.GET();
        if(code != HTTP_CODE_OK)
        {
            pmLogging.LogLn("[HTTP] GET... failed: " + (code < 0 ? HTTPClient::errorToString(code) : String(code)));
            http.end();
            return false;
        }

        JsonDocument doc;
        bool ok = parseAnswer(http.getStream(), doc);
        http.end();

        if(!ok)
            return false;

        for(JsonVariant item : doc.as<JsonArray>())
        {
            Station station;
            if(readStation(item, station))
                out.push_back(station);
        }

        return true;
    }
}
