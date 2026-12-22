// Eight push buttons on a PCF8574 port expander (button pressed = pin low),
// with debouncing, edge detection, optional auto repeat and long press.

#ifndef BUTTONPANEL_H
#define BUTTONPANEL_H

#include <Arduino.h>
#include <Wire.h>
#include "port_expander.hpp"
#include <radio_logic.h>

class ButtonPanel
{
    private:
        PortExpander _expander;
        RadioLogic::ButtonBank _bank;
        unsigned long _lastRead = 0;
        const char *_name;

        static const unsigned long PollIntervalMs = 20;

    public:
        // repeatMask: buttons that fire repeatedly while they are held
        ButtonPanel(const char *name, uint8_t repeatMask = 0);

        void Setup(TwoWire *twowire, uint8_t adr);
        bool IsActive() const { return _expander.IsActive(); }

        // Reads the expander right now. Bit set = button is down. Not debounced.
        // 0 if it cannot be read.
        uint8_t ReadRaw();

        // Call regularly. Returns the buttons that fire now (bit mask).
        uint8_t Loop();

        // Debounced state, bit set = button is held down
        uint8_t Held() const { return _bank.Held(); }

        // Buttons held for a long time since the last call, each press once
        uint8_t TakeLongPressed() { return _bank.TakeLongPressed(); }
};

#endif
