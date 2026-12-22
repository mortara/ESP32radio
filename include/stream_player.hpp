// Plays an MP3/AAC stream from the internet through the VS1053.
//
// The stream is read by a task of its own, so that slow displays or buttons can
// never starve the decoder. The public functions are for the main loop task.

#ifndef STREAM_PLAYER_H
#define STREAM_PLAYER_H

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <radio_logic.h>

class StreamPlayer
{
    public:
        enum class State : uint8_t { Idle, Connecting, Playing, Failed };

        // Creates the audio task
        void Begin();

        // Plays this address until told otherwise. A stream that fails or ends
        // is opened again and again.
        void Play(const String &url);
        void Stop() { _wantPlay = false; }

        State GetState() const { return _state; }
        bool Playing() const { return _state == State::Playing; }

        // Since the last Play()
        uint32_t BytesPlayed() const { return _bytesPlayed; }

        // True once after the stream has sent a title ("Artist - Song")
        bool TakeTitle(String &title);

    private:
        static const size_t BufferSize = 1024;
        static const unsigned long NoDataTimeoutMs = 10000UL;
        static const unsigned long ReconnectDelayMs = 3000UL;
        static const uint16_t HttpTimeoutMs = 5000;
        static const int MaxRedirects = 5;

        // ---- shared between main loop and audio task ----------------------
        SemaphoreHandle_t _shared = nullptr;        // guards _requestUrl and _sharedTitle
        String _requestUrl;
        char _sharedTitle[RadioLogic::IcyParser::TitleSize] = {0};
        std::atomic<uint32_t> _requestSerial{0};    // changes with every new stream request
        std::atomic<uint32_t> _titleSerial{0};      // changes with every new stream title
        std::atomic<bool> _wantPlay{false};
        std::atomic<State> _state{State::Idle};
        std::atomic<uint32_t> _bytesPlayed{0};

        // ---- main loop only -----------------------------------------------
        uint32_t _seenTitleSerial = 0;

        // ---- audio task only ----------------------------------------------
        TaskHandle_t _audioTask = nullptr;
        HTTPClient _http;
        WiFiClient _plainClient;
        WiFiClientSecure *_secureClient = nullptr;
        WiFiClient *_stream = nullptr;              // nullptr: no stream is open
        String _url;
        uint32_t _serial = 0;                       // the request _url belongs to
        unsigned long _retryAt = 0;
        RadioLogic::IcyParser _icy;
        uint8_t _buffer[BufferSize];
        size_t _bufferLen = 0;
        size_t _bufferPos = 0;
        unsigned long _lastData = 0;

        static void audioTaskEntry(void *self);
        void audioTask();
        void takeRequest();
        bool connect();
        bool openStream();
        int request(const String &url);
        bool startStream(const String &url);
        String redirectTarget(const String &url);
        WiFiClient &clientFor(const String &url);
        void closeStream();
        bool pumpStream();
        void fillBuffer(int available);
        void feedDecoder();
        void publishTitle();
        static void log(const String &text);
};

#endif
