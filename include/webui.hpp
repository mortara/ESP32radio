// The radio's own web page ("/") and the small API behind it.
//
//   GET  /            the page (web/index.html, embedded into the firmware)
//   GET  /api/state   everything the page shows, as JSON
//   POST /api/cmd     c=<command character>  or  a=<action>&v=<value>
//
//   GET  /stations           the stations page (web/stations.html)
//   GET  /api/stations       all preset lists: {"inet":[{name,url}],"bands":[{id,input,fm,min,max,presets}]}
//   POST /api/stations-save  list=<inet|band name>&data=<JSON array, one entry per preset>
//   POST /api/stations-play  list=<inet|band name>&value=<address|frequency>[&name=<name>]
//
// The web server answers in its own task. It never touches the radio's
// objects: the main loop publishes a finished JSON snapshot, and commands
// are handed to the main loop through UiQueue.

#ifndef WEBUI_H
#define WEBUI_H

#include <Arduino.h>

namespace WebUi
{
    // Registers the routes. Call it before the network task starts.
    void Begin();

    // A browser asked for the state within the last seconds. Without one
    // the main loop does not need to build snapshots.
    bool Wanted();

    // Main loop: the current state as JSON text
    void Publish(String &&json);

    // Main loop: the preset lists as JSON text, whenever they have changed
    void PublishStations(String &&json);
}

#endif