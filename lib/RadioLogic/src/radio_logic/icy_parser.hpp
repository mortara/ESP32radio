// ICY metadata of SHOUTcast/Icecast streams.

#ifndef RADIO_LOGIC_ICY_PARSER_HPP
#define RADIO_LOGIC_ICY_PARSER_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace RadioLogic
{

// Extracts the value of StreamTitle='...'; from an ICY metadata block.
// Returns false if the block has no title.
inline bool ParseStreamTitle(const char *meta, char *out, size_t outSize)
{
    if (meta == NULL || out == NULL || outSize == 0)
        return false;

    out[0] = '\0';

    const char *key = "StreamTitle='";
    const char *start = strstr(meta, key);
    if (start == NULL)
        return false;

    start += strlen(key);

    // The title itself may contain apostrophes, the value ends with ';
    const char *end = strstr(start, "';");
    if (end == NULL)
        end = strrchr(start, '\'');
    if (end == NULL)
        end = start + strlen(start);

    size_t len = (size_t)(end - start);
    if (len >= outSize)
        len = outSize - 1;

    memcpy(out, start, len);
    out[len] = '\0';
    return true;
}

// Splits a SHOUTcast/Icecast stream with interleaved metadata ("icy-metaint")
// into audio data and the current stream title.
class IcyParser
{
public:
    static const size_t MetaBufferSize = 512;
    static const size_t TitleSize = 128;

    IcyParser() { Reset(0); }

    // metaInt: number of audio bytes between two metadata blocks,
    // 0 or negative if the stream carries no metadata.
    void Reset(int metaInt)
    {
        _metaInt = metaInt > 0 ? (uint32_t)metaInt : 0;
        _audioLeft = _metaInt;
        _metaLeft = 0;
        _metaPos = 0;
        _state = StateAudio;
        _title[0] = '\0';
        _titleChanged = false;
    }

    // Consumes n input bytes and writes the contained audio bytes to out.
    // out needs room for n bytes and may be the same buffer as in.
    // Returns the number of audio bytes written.
    size_t Feed(const uint8_t *in, size_t n, uint8_t *out)
    {
        if (_metaInt == 0)
        {
            if (out != in)
                memmove(out, in, n);
            return n;
        }

        size_t written = 0;

        for (size_t i = 0; i < n; i++)
        {
            uint8_t b = in[i];

            switch (_state)
            {
            case StateAudio:
                out[written++] = b;
                if (--_audioLeft == 0)
                    _state = StateLength;
                break;

            case StateLength:
                beginMetaBlock(b);
                break;

            case StateMeta:
                addMetaByte((char)b);
                break;
            }
        }

        return written;
    }

    const char *Title() const { return _title; }

    // True once after the title changed.
    bool TakeTitleChanged()
    {
        bool changed = _titleChanged;
        _titleChanged = false;
        return changed;
    }

private:
    enum State
    {
        StateAudio,
        StateLength,
        StateMeta
    };

    void continueAudio()
    {
        _audioLeft = _metaInt;
        _state = StateAudio;
    }

    // The length byte counts in units of 16 bytes, 0 = no metadata this time
    void beginMetaBlock(uint8_t lengthByte)
    {
        _metaLeft = (uint32_t)lengthByte * 16U;
        _metaPos = 0;

        if (_metaLeft == 0)
            continueAudio();
        else
            _state = StateMeta;
    }

    // What does not fit into the buffer is dropped
    void addMetaByte(char c)
    {
        if (_metaPos < MetaBufferSize - 1)
            _meta[_metaPos++] = c;

        if (--_metaLeft > 0)
            return;

        _meta[_metaPos] = '\0';
        takeTitle();
        continueAudio();
    }

    void takeTitle()
    {
        char title[TitleSize];
        if (!ParseStreamTitle(_meta, title, sizeof(title)) || strcmp(title, _title) == 0)
            return;

        memcpy(_title, title, sizeof(_title));
        _titleChanged = true;
    }

    uint32_t _metaInt;
    uint32_t _audioLeft;
    uint32_t _metaLeft;
    size_t _metaPos;
    State _state;
    char _meta[MetaBufferSize];
    char _title[TitleSize];
    bool _titleChanged;
};

} // namespace RadioLogic

#endif
