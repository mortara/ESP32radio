#include <Arduino.h>

#define PREFER_SDFAT_LIBRARY YES
#include <Adafruit_VS1053.h>
#include "pmCommonLib.hpp"
#include "pins.h"

#ifndef VS1053_h
#define VS1053_h

class VS1053Player
{
    public:
        // The chip takes data in chunks of up to this size while DREQ is high
        static constexpr size_t MaxChunk = 32;

    private:
        Adafruit_VS1053_FilePlayer  *_player = nullptr;

        // VS1053 attenuation: 0 = loudest, 254 = silent
        uint8_t _volume = 10;
        bool _active = false;
        bool _playing = false;

        // The chip is used by the audio task (data) and the main loop (volume)
        SemaphoreHandle_t _lock = nullptr;

        static constexpr uint8_t QuietestVolume = 100;

        // Idle state to save power: analog part off, clock multiplier off.
        // Both expect the caller to hold the chip lock.
        void powerDown();
        void powerUp();

    public:
        void Setup();

        void Begin();
        void End();
        void SetVolume(uint8_t vol);
        uint8_t GetVolume() { return _volume; }

        // Positive steps = louder
        void ChangeVolume(int steps);

        // Sends up to MaxChunk bytes of stream data. Returns false if the chip
        // was not ready; the data has to be sent again then.
        bool PlayData(uint8_t *data, uint8_t size);

        // Short test tone. Blocks for about a second.
        void Beep();
        void DisplayInfo();
};

extern VS1053Player MP3Player;

#endif
