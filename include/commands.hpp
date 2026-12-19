// All commands the radio understands. The character values are what is typed
// on the serial console / WebSerial.

#ifndef COMMANDS_H
#define COMMANDS_H

#include <Arduino.h>

enum class Command : char
{
    None = ' ',

    // Input selection
    InputLW = 'a',
    InputMW = 'b',
    InputSW1 = 'c',
    InputSW2 = 'd',
    InputSW3 = 'e',
    InputFM = 'f',
    InputAux = 'g',
    InputInternet = 'h',

    // Presets
    Preset1 = '1',
    Preset2 = '2',
    Preset3 = '3',
    Preset4 = '4',
    Preset5 = '5',
    Preset6 = '6',
    Preset7 = '7',
    Preset8 = '8',

    // Tuning. Tuner: frequency / seek. Internet radio: station search.
    SeekUp = 'u',       // tuner: seek up            internet: next station
    SeekDown = 'z',     // tuner: seek down          internet: previous station
    SeekStop = 't',     // tuner: stop seek          internet: toggle search mode
    StepUp = 'o',       // tuner: small step up      internet: next category
    StepDown = 'i',     // tuner: small step down    internet: previous category
    BigStepUp = 'I',    // tuner: big step up        internet: next country
    BigStepDown = 'O',  // tuner: big step down      internet: previous country

    VolumeUp = '+',
    VolumeDown = '-',
    Beep = 'B',         // VS1053 sine test

    SpeakerToggle = 's',
    PowerSaveMore = 'p',
    PowerSaveLess = 'P',
    FanOn = 'x',
    FanOff = 'X',

    // Diagnostics
    SensorInfo = 'j',
    DeviceInfo = 'J',
    WifiInfo = 'w',
    LoopTimeInfo = 'L',
    ScanI2C = 'D',
    MeterTest = 'm',    // analog meters: start, middle, end of the scale, off

    SyncTime = 'n',
    WifiConnect = 'v',
    WifiDisconnect = 'V',
    Restart = 'q',
};

// Converts an input character to a command. Unknown characters give None.
inline Command CommandFromChar(char ch)
{
    switch (ch)
    {
    case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': case 'g': case 'h':
    case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8':
    case 'u': case 'z': case 't': case 'o': case 'i': case 'I': case 'O':
    case '+': case '-': case 'B':
    case 's': case 'p': case 'P': case 'x': case 'X':
    case 'j': case 'J': case 'w': case 'L': case 'D': case 'm':
    case 'n': case 'v': case 'V': case 'q':
        return static_cast<Command>(ch);
    default:
        return Command::None;
    }
}

inline bool IsPresetCommand(Command cmd)
{
    return cmd >= Command::Preset1 && cmd <= Command::Preset8;
}

// 0..7 for Preset1..Preset8
inline uint8_t PresetIndex(Command cmd)
{
    return (uint8_t)(static_cast<char>(cmd) - '1');
}

inline Command PresetCommand(uint8_t index)
{
    return static_cast<Command>('1' + index);
}

#endif
