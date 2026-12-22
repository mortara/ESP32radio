// Central place for all pin assignments, I2C addresses and tuning constants.

#ifndef PINS_H
#define PINS_H

#include <Arduino.h>
#include <radio_logic.h>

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
}

// The three analog meters of the front, driven by an MCP4728 DAC. The chip
// may be on either I2C bus, it is searched on both.
namespace Meters
{
    // Output of the MCP4728: 0 = VA, 1 = VB, 2 = VC, 3 = VD
    constexpr int FREQUENCY_CHANNEL = 0;   // right meter
    constexpr int SIGNAL_CHANNEL = 1;      // left meter
    constexpr int TUNING_CHANNEL = 2;      // middle meter

    // The tuning meter has its zero in the middle and needs both polarities.
    // It is connected between VC and VD instead of VC and ground: VD stays at
    // half the supply voltage, so VC can go above and below it.
    constexpr int TUNING_ZERO_CHANNEL = 3;
    constexpr uint16_t TUNING_DAC_ZERO = 2048;

    // Trimming: the DAC values (0..4095 = 0 V..supply voltage) that put the
    // needle on the start and on the end of the scale. Command 'm' holds all
    // meters at the start, the middle and the end to find them. With START
    // larger than END a meter runs the other way round.
    constexpr uint16_t SIGNAL_DAC_START = 0;
    constexpr uint16_t SIGNAL_DAC_END = 4095;
    constexpr uint16_t TUNING_DAC_START = 0;      // "-" end
    constexpr uint16_t TUNING_DAC_END = 4095;     // "+" end
    constexpr uint16_t FREQUENCY_DAC_START = 0;
    constexpr uint16_t FREQUENCY_DAC_END = 4095;

    // The FM scale is not evenly divided: the marks (in 10 kHz) and the DAC
    // values that put the needle on them, read on the real meter. More marks
    // make it more exact. Find them with the slider on the debug page.
    constexpr RadioLogic::ScalePoint FREQUENCY_FM_SCALE[] = {
        {8800, FREQUENCY_DAC_START},
        {9350, 1017},
        {9800, 1453},
        {10800, FREQUENCY_DAC_END},
    };
}

namespace I2CAddress
{
    // Bus 1
    constexpr uint8_t TUNER = 0x11;
    constexpr uint8_t CLOCK_BUTTONS = 0x20;
    constexpr uint8_t CLOCK_DISPLAY = 0x27;
    constexpr uint8_t POWER_SENSOR = 0x40;
    constexpr uint8_t REAL_TIME_CLOCK = 0x68;
    constexpr uint8_t TEMPERATURE_SENSOR = 0x77;

    // Bus 2
    constexpr uint8_t PRESELECT_LEDS = 0x21;
    constexpr uint8_t TUNER_BUTTONS = 0x22;
    constexpr uint8_t PRESELECT_BUTTONS = 0x23;
    constexpr uint8_t CHANNEL_RELAIS = 0x24;
    constexpr uint8_t CHANNEL_BUTTONS = 0x25;

    // Bus 1 or 2
    constexpr uint8_t METER_DAC = 0x60;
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
    // Wide band on purpose: with only 5 K between the two the fan
    // switched on and off every few minutes.
    constexpr float FAN_ON_TEMPERATURE = 48.0f;
    constexpr float FAN_OFF_TEMPERATURE = 38.0f;

    // Main loop watchdog: the device restarts if the loop hangs this long
    constexpr uint32_t LOOP_WATCHDOG_MS = 15000;

    constexpr uint8_t PRESET_COUNT = 8;
}

#endif
