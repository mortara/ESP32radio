// Central place for all pin assignments, I2C addresses and tuning constants.

#ifndef PINS_H
#define PINS_H

#include <Arduino.h>

namespace Pins
{
    // I2C bus 1 (Wire): clock buttons, Si4735, clock display, INA219, BMP180, RTC
    constexpr int I2C1_SDA = 42;
    constexpr int I2C1_SCL = 41;

    // I2C bus 2: preselect LEDs, tuner/preselect/channel buttons, channel relais
    constexpr int I2C2_SDA = 39;
    constexpr int I2C2_SCL = 40;

    constexpr int SPEAKER_RELAIS = 21;
    constexpr int FAN = 10;

    // VS1053 (hardware SPI, routed to these pins)
    constexpr int VS1053_CLK = 6;
    constexpr int VS1053_MISO = 7;
    constexpr int VS1053_MOSI = 18;
    constexpr int VS1053_RESET = -1;
    constexpr int VS1053_XDCS = 4;
    constexpr int VS1053_SD_CS = 5;
    constexpr int VS1053_MP3_CS = 16;
    constexpr int VS1053_DREQ = 15;

    constexpr int SI4735_RESET = 47;

    // MAX7219 frequency display (software SPI)
    constexpr int FREQ_DISPLAY_CLOCK = 3;
    constexpr int FREQ_DISPLAY_DATA = 8;
    constexpr int FREQ_DISPLAY_CS = 46;

    constexpr int ROTARY_CW = 45;
    constexpr int ROTARY_CCW = 48;
    constexpr int ROTARY_SWITCH = 14;

    // Analog meters, driven by PWM. -1 = not connected.
    // (The ESP32-S3 has no DAC; the old DAC pins 25/26 do not exist on it.)
    constexpr int FREQUENCY_METER = -1;
    constexpr int SIGNAL_METER = -1;
}

namespace I2CAddress
{
    // Bus 1
    constexpr uint8_t CLOCK_BUTTONS = 0x20;
    constexpr uint8_t CLOCK_DISPLAY = 0x27;
    constexpr uint8_t POWER_SENSOR = 0x40;
    constexpr uint8_t TEMPERATURE_SENSOR = 0x77;

    // Bus 2
    constexpr uint8_t PRESELECT_LEDS = 0x21;
    constexpr uint8_t TUNER_BUTTONS = 0x22;
    constexpr uint8_t PRESELECT_BUTTONS = 0x23;
    constexpr uint8_t CHANNEL_RELAIS = 0x24;
    constexpr uint8_t CHANNEL_BUTTONS = 0x25;
}

namespace Config
{
    // Name used for MQTT topics / Home Assistant
    constexpr const char *DEVICE_NAME = "ESP32Radio";
    constexpr const char *MANUFACTURER = "Patrick Mortara";
    constexpr const char *MODEL = "RS555";

    // 80 MHz is the lowest clock WiFi works with and saves power compared to
    // 160. The setting "cpu frequency" of pmCommonLib overrides it when set.
    constexpr uint32_t CPU_FREQUENCY_MHZ = 80;

    // WiFi modem sleep: the receiver only wakes for the beacons of the access
    // point instead of listening all the time. Applied once connected.
    constexpr bool WIFI_MODEM_SLEEP = true;

    // Also while an internet stream plays. Saves less there and may cause
    // dropouts with access points that hold data back for long: test first.
    constexpr bool WIFI_MODEM_SLEEP_WHILE_STREAMING = false;

    // Bus 1 runs slowly on purpose (long wires inside the cabinet).
    // Raise it if the wiring allows, the clock display gets much faster.
    constexpr uint32_t I2C1_FREQUENCY = 10000;

    // Fan control for the rectifier bridge
    constexpr float FAN_ON_TEMPERATURE = 45.0f;
    constexpr float FAN_OFF_TEMPERATURE = 40.0f;

    // Main loop watchdog: the device restarts if the loop hangs this long
    constexpr uint32_t LOOP_WATCHDOG_MS = 15000;

    constexpr uint8_t PRESET_COUNT = 8;
}

#endif
