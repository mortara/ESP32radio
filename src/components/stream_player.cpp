#include "stream_player.hpp"
#include "lock.hpp"
#include "pmCommonLib.hpp"
#include "taskqueue.hpp"
#include "vs1053.hpp"
#include <algorithm>

namespace
{
    const char *const UserAgent = "ESP32Radio/1.0";

    // request() could not even start, besides the status codes of HTTPClient
    const int InvalidUrl = 0;

    bool isRedirect(int code)
    {
        return code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
    }
}

// ---------------------------------------------------------------------------
// Main loop side
// ---------------------------------------------------------------------------

void StreamPlayer::Begin()
{
    _shared = xSemaphoreCreateMutex();

    // On the other core than the main loop: the decoder must never run dry
    // because a display update or an I2C device is slow, and connecting to an
    // https stream must not freeze the front panel.
    xTaskCreatePinnedToCore(audioTaskEntry, "Audio", 16384, this, 2, &_audioTask, 0);
}

void StreamPlayer::Play(const String &url)
{
    _bytesPlayed = 0;

    {
        Lock lock(_shared);
        _requestUrl = url;
        _sharedTitle[0] = '\0';
    }

    _requestSerial++;
    _wantPlay = true;
}

bool StreamPlayer::TakeTitle(String &title)
{
    uint32_t serial = _titleSerial;
    if(serial == _seenTitleSerial)
        return false;
    _seenTitleSerial = serial;

    Lock lock(_shared);
    title = _sharedTitle;
    return true;
}

// ---------------------------------------------------------------------------
// Audio task
// ---------------------------------------------------------------------------

// The logging library is not thread safe, so the main loop does the logging
void StreamPlayer::log(const String &text)
{
    UiQueue.Post([text]() { pmLogging.LogLn(text); });
}

void StreamPlayer::audioTaskEntry(void *self)
{
    static_cast<StreamPlayer *>(self)->audioTask();
}

void StreamPlayer::audioTask()
{
    _retryAt = millis();

    for(;;)
    {
        if(!_wantPlay)
        {
            closeStream();
            _state = State::Idle;
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        takeRequest();

        if(_stream == nullptr && !connect())
            continue;

        if(!pumpStream())
        {
            closeStream();
            _state = State::Connecting;
            _retryAt = millis() + ReconnectDelayMs;
            log("Stream lost, reconnecting ...");
        }

        publishTitle();
    }
}

// Another stream has been requested: forget the one that plays
void StreamPlayer::takeRequest()
{
    uint32_t requested = _requestSerial;
    if(requested == _serial)
        return;

    closeStream();

    {
        Lock lock(_shared);
        _url = _requestUrl;
    }
    _serial = requested;
    _retryAt = millis();
}

// Opens the stream if it is time for that. False if there is none yet.
bool StreamPlayer::connect()
{
    if(WiFi.status() != WL_CONNECTED || (int32_t)(millis() - _retryAt) < 0)
    {
        vTaskDelay(pdMS_TO_TICKS(100));
        return false;
    }

    _state = State::Connecting;

    if(!openStream())
    {
        _state = State::Failed;
        _retryAt = millis() + ReconnectDelayMs;
        return false;
    }

    _state = State::Playing;
    return true;
}

bool StreamPlayer::openStream()
{
    String url = _url;

    // Redirects are followed by hand, because they may switch between http and https
    for(int hop = 0; hop < MaxRedirects; hop++)
    {
        int code = request(url);

        if(code == HTTP_CODE_OK)
            return startStream(url);

        if(!isRedirect(code))
        {
            if(code != InvalidUrl)
                log("Stream " + url + " failed: " + (code < 0 ? HTTPClient::errorToString(code) : String(code)));
            _http.end();
            return false;
        }

        url = redirectTarget(url);
        _http.end();

        if(url.length() == 0)
            return false;
    }

    log("Too many redirects: " + _url);
    return false;
}

WiFiClient &StreamPlayer::clientFor(const String &url)
{
    if(!url.startsWith("https://"))
        return _plainClient;

    if(_secureClient == nullptr)
    {
        _secureClient = new WiFiClientSecure();
        // Radio streams are public; the certificate is not verified
        _secureClient->setInsecure();
    }

    return *_secureClient;
}

// Returns the HTTP status code, an error of the HTTP client (negative) or InvalidUrl
int StreamPlayer::request(const String &url)
{
    static const char *headerKeys[] = {"icy-metaint", "Location"};

    _http.setReuse(false);
    _http.useHTTP10(true);
    _http.setConnectTimeout(HttpTimeoutMs);
    _http.setTimeout(HttpTimeoutMs);
    _http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    _http.setUserAgent(UserAgent);

    if(!_http.begin(clientFor(url), url))
    {
        log("Invalid stream url: " + url);
        return InvalidUrl;
    }

    // Ask the server to embed the current title into the stream
    _http.addHeader("Icy-MetaData", "1");
    _http.collectHeaders(headerKeys, 2);

    return _http.GET();
}

bool StreamPlayer::startStream(const String &url)
{
    _stream = _http.getStreamPtr();
    if(_stream == nullptr)
    {
        _http.end();
        return false;
    }

    _icy.Reset(_http.header("icy-metaint").toInt());
    _bufferLen = _bufferPos = 0;
    _lastData = millis();

    log("Stream started: " + url);
    return true;
}

// Where the current answer redirects to, empty if it does not say
String StreamPlayer::redirectTarget(const String &url)
{
    String location = _http.header("Location");
    if(!location.startsWith("/"))
        return location;

    // Relative to the current host
    int hostEnd = url.indexOf('/', url.indexOf("://") + 3);
    return (hostEnd < 0 ? url : url.substring(0, hostEnd)) + location;
}

void StreamPlayer::closeStream()
{
    if(_stream == nullptr)
        return;

    _http.end();
    _stream = nullptr;
    _bufferLen = _bufferPos = 0;
}

// Moves data from the network to the decoder. Returns false when the stream
// has ended or stalled and should be opened again.
bool StreamPlayer::pumpStream()
{
    if(_bufferPos >= _bufferLen)
    {
        int available = _stream->available();

        if(available <= 0)
        {
            if(!_stream->connected() || millis() - _lastData > NoDataTimeoutMs)
                return false;

            vTaskDelay(pdMS_TO_TICKS(5));
            return true;
        }

        fillBuffer(available);
    }

    feedDecoder();

    // A decoder that takes no data at all for a long time is stuck as well
    if(_bufferPos < _bufferLen && millis() - _lastData > 3 * NoDataTimeoutMs)
        return false;

    vTaskDelay(1);
    return true;
}

void StreamPlayer::fillBuffer(int available)
{
    int n = _stream->read(_buffer, std::min<int>(available, BufferSize));
    if(n <= 0)
        return;

    _lastData = millis();

    // Takes the metadata out, in place
    _bufferLen = _icy.Feed(_buffer, (size_t)n, _buffer);
    _bufferPos = 0;
}

void StreamPlayer::feedDecoder()
{
    while(_bufferPos < _bufferLen)
    {
        size_t n = std::min<size_t>(_bufferLen - _bufferPos, VS1053Player::MaxChunk);

        // The decoder's buffer is full: try again in a moment
        if(!MP3Player.PlayData(&_buffer[_bufferPos], (uint8_t)n))
            return;

        _bufferPos += n;
        _bytesPlayed += n;
    }
}

// Publishes a new title, unless another stream has been requested meanwhile
void StreamPlayer::publishTitle()
{
    if(!_icy.TakeTitleChanged() || _serial != _requestSerial)
        return;

    {
        Lock lock(_shared);
        strlcpy(_sharedTitle, _icy.Title(), sizeof(_sharedTitle));
    }
    _titleSerial++;
}
