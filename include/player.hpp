// Common interface of all audio sources (tuner, internet radio, aux input).
// The Radio class only talks to the currently active player through this.

#ifndef PLAYER_H
#define PLAYER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "commands.hpp"

class Player
{
    public:
        virtual ~Player() {}

        // Called when the player becomes the active source.
        // Returns the preset (0..7) it starts with.
        virtual uint8_t Start() = 0;

        // Called when another source takes over
        virtual void Stop() = 0;

        // Called from the main loop while the player is active
        virtual void Loop() = 0;

        // Tuning, volume and other player specific commands
        virtual void HandleCommand(Command cmd) = 0;

        virtual void SwitchPreset(uint8_t /* num */) {}
        virtual bool HasPresets() const { return false; }
        virtual uint8_t CurrentPreset() const { return 0; }

        virtual String GetFreqDisplayText() = 0;
        virtual String GetClockDisplayText() = 0;

        // Font index for the frequency display
        virtual uint8_t FreqDisplayFont() { return 0; }

        virtual void DisplayInfo() {}

        // Fills in what the web page shows for this source
        virtual void WebState(JsonObject out) { out["type"] = "aux"; }
};

#endif
