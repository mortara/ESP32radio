#include "clock_display.hpp"
#include <radio_logic.h>

void ClockDisplayClass::StartUp(uint8_t adr)
{
    i2cdevice::Setup(&Wire, adr);

    memset(_shown, ' ', sizeof(_shown));
    for(uint8_t row = 0; row < Rows; row++)
        _shown[row][Columns] = '\0';

    if(!isActive())
    {
        pmLogging.LogLn("clock display not found");
        return;
    }

    pmLogging.LogLn("Initialize clock display");

    _lcd = new hd44780_I2Cexp(adr);
    _lcd->begin(Columns, Rows);

    _active = true;
}

// Sends only the part of the row that differs from what the LCD shows.
// The I2C bus is slow, a full row costs a noticeable amount of time.
void ClockDisplayClass::writeRow(uint8_t row, const char *text)
{
    char target[Columns + 1];
    size_t len = strlen(text);
    for(uint8_t i = 0; i < Columns; i++)
        target[i] = i < len ? text[i] : ' ';
    target[Columns] = '\0';

    int first = -1;
    int last = -1;
    for(uint8_t i = 0; i < Columns; i++)
    {
        if(target[i] != _shown[row][i])
        {
            if(first < 0)
                first = i;
            last = i;
        }
    }

    if(first < 0)
        return;

    memcpy(_shown[row], target, sizeof(target));

    if(!_active || _lcd == nullptr)
        return;

    char part[Columns + 1];
    size_t count = (size_t)(last - first + 1);
    memcpy(part, &target[first], count);
    part[count] = '\0';

    _lcd->setCursor(first, row);
    _lcd->print(part);
}

void ClockDisplayClass::DisplayText(String text, uint8_t row)
{
    if(row >= Rows)
        return;

    // The HD44780 character set has no UTF-8
    char ascii[160];
    RadioLogic::ToDisplayAscii(text.c_str(), ascii, sizeof(ascii));

    if(_texts[row] == ascii)
        return;

    _texts[row] = ascii;

    if(row == 0)
    {
        _scroll_row1_offset = 0;
        _scroll_row1_timer = millis();
    }

    writeRow(row, ascii);
}

String ClockDisplayClass::GetText(uint8_t row)
{
    if(row >= Rows)
        return "";

    return _texts[row];
}

void ClockDisplayClass::Loop()
{
    if(!_active || _texts[0].length() <= Columns)
        return;

    unsigned long now = millis();
    if(now - _scroll_row1_timer <= 500UL)
        return;
    _scroll_row1_timer = now;

    // The text runs through endlessly with a gap of three spaces
    const String &text = _texts[0];
    size_t cycle = text.length() + 3;

    _scroll_row1_offset++;
    if(_scroll_row1_offset >= cycle)
        _scroll_row1_offset = 0;

    char buf[Columns + 1];
    for(uint8_t i = 0; i < Columns; i++)
    {
        size_t pos = (_scroll_row1_offset + i) % cycle;
        buf[i] = pos < text.length() ? text[pos] : ' ';
    }
    buf[Columns] = '\0';

    writeRow(0, buf);
}

void ClockDisplayClass::TurnOnOff(bool on)
{
    pmLogging.LogLn("turning clock display on/off: " + String(on));

    if(!_active || _lcd == nullptr)
        return;

    if(on)
        _lcd->backlight();
    else
        _lcd->noBacklight();
}

ClockDisplayClass ClockDisplay;
