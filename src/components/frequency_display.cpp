#include "frequency_display.hpp"
#include <radio_logic.h>

FrequencyDisplay::FrequencyDisplay()
{
    pmLogging.LogLn("Setup frequency display ...");

    _u8g2 = new U8G2_MAX7219_32X8_F_4W_SW_SPI(U8G2_R2, /* clock=*/ Pins::FREQ_DISPLAY_CLOCK, /* data=*/ Pins::FREQ_DISPLAY_DATA, /* cs=*/ Pins::FREQ_DISPLAY_CS, /* dc=*/ U8X8_PIN_NONE, /* reset=*/ U8X8_PIN_NONE);
    if(!_u8g2->begin())
    {
        pmLogging.LogLn("display not found!");
        return;
    }
    _active = true;
    _u8g2->setContrast(3);

    _u8g2->clearBuffer();					// clear the internal memory
    SetFont(0);
    _u8g2->drawStr(_currentFont._xoffset,_currentFont._yoffset,"HELLO!");
    _u8g2->sendBuffer();
    _lastUpdate = _lastMarqueeUpdate = millis();
}

void FrequencyDisplay::SetFont(uint8_t fontindx)
{
    if(!_active || fontindx >= 2)
        return;

    if(_currentFontIndex == fontindx)
        return;

    _currentFont = _fontsettings[fontindx];
    _u8g2->setFont(_currentFont._font);
    _currentFontIndex = fontindx;
}

void FrequencyDisplay::DisplayText(String text, uint8_t font)
{
    if(!_active)
        return;

    // The fonts in use have no UTF-8 glyphs
    char ascii[160];
    RadioLogic::ToDisplayAscii(text.c_str(), ascii, sizeof(ascii));

    if(_displayText_original == ascii && _currentFontIndex == font)
        return;

    SetFont(font);

    _displayText_original = ascii;

    if(_displayText_original.length() > _max_chars)
        _displayText = _displayText_original + " " + _displayText_original;
    else
        _displayText = _displayText_original;

    _update = true;
    _start_x = 0;
}

void FrequencyDisplay::updateScreen()
{
    if(!_active)
        return;

    _u8g2->clearBuffer();					// clear the internal memory
    _u8g2->drawStr((int)_currentFont._xoffset - _start_x, _currentFont._yoffset,_displayText.c_str());
    _u8g2->sendBuffer();
}

void FrequencyDisplay::Loop()
{
    if(!_active)
        return;

    unsigned long now = millis();

    if(_displayText_original.length() > _max_chars)
    {
        // Long text: scroll one pixel per step, longer texts scroll faster
        unsigned long interval = RadioLogic::MarqueeInterval(_marquee_update_interval, _displayText_original.length());

        if((now - _lastMarqueeUpdate) >= interval)
        {
            _start_x++;
            if(_start_x > (int)((_displayText_original.length() + 1) * _currentFont._fontwidth))
                _start_x = 0;

            _lastMarqueeUpdate = now;
            _update = true;
        }
    }
    else
    {
        if((now - _lastUpdate) < 300)
            return;
        _lastUpdate = now;

        // Short texts are shifted to the right a little
        int x = _displayText.length() <= 5 ? -(int)_displayText.length() : 0;
        if(x != _start_x)
        {
            _start_x = x;
            _update = true;
        }
    }

    if(_update)
    {
        updateScreen();
        _update = false;
    }
}

void FrequencyDisplay::TurnOnOff(bool on)
{
    if(!_active)
        return;

    _u8g2->setPowerSave(!on);
}
