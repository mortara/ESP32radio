// All commands the radio understands. The character values are what is typed
// on the serial console / WebSerial.

#ifndef COMMANDS_H
#define COMMANDS_H

#include <Arduino.h>
#include <string.h>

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
    static const char known[] = "abcdefgh" "12345678" "uztoiIO" "+-B" "spPxX" "jJwLDm" "nvVq";

    // strchr() also finds the 0 at the end
    if (ch == '\0' || strchr(known, ch) == nullptr)
        return Command::None;

    return static_cast<Command>(ch);
}

inline bool IsInputCommand(Command cmd)
{
    return cmd >= Command::InputLW && cmd <= Command::InputInternet;
}

// The inputs are numbered 1..8 in the order of their buttons, see Input in radio.hpp
inline uint8_t InputNumber(Command cmd)
{
    return (uint8_t)(static_cast<char>(cmd) - 'a' + 1);
}

inline Command InputCommand(uint8_t number)
{
    return static_cast<Command>('a' + number - 1);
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
