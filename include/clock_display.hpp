#include <Arduino.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include <SPI.h>
#include "pmCommonLib.hpp"

#ifndef CLOCKDISPLAY_H
#define CLOCKDISPLAY_H

// 16x2 character LCD. Only used from the main loop task.
class ClockDisplayClass : i2cdevice
{
    private:
        static const uint8_t Columns = 16;
        static const uint8_t Rows = 2;

        hd44780_I2Cexp *_lcd = nullptr;
        String _texts[Rows];

        // What is on the LCD right now, to send only the characters that changed
        char _shown[Rows][Columns + 1];

        unsigned long _scroll_row1_timer = 0;
        size_t _scroll_row1_offset = 0;
        bool _active = false;

        void writeRow(uint8_t row, const char *text);

    public:

        void StartUp(uint8_t adr);

        // Text is converted to ASCII; row 0 scrolls if it is longer than the display
        void DisplayText(String text, uint8_t row);
        String GetText(uint8_t row);
        void Loop();
        void TurnOnOff(bool on);

};

extern ClockDisplayClass ClockDisplay;

#endif
