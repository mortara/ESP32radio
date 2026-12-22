#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "pmCommonLib.hpp"
#include "pins.h"
#include "debughardware.hpp"
#include <radio_logic.h>

#ifdef PMCOMMONLIB_HAS_DEBUG

namespace
{
    // The VS1053 tells about itself in its SCI registers. Read with plain
    // SPI transfers, so nothing of the chip's state changes (the player
    // library resets it when it starts).
    const uint8_t VS1053_SCI_READ = 0x03;
    const uint8_t VS1053_SCI_MODE = 0x00;
    const uint8_t VS1053_SCI_STATUS = 0x01;
    const uint8_t VS1053_SCI_VOLUME = 0x0B;

    void prepareVs1053()
    {
        // All three chip selects idle before the bus starts
        const int selects[] = {Pins::VS1053_MP3_CS, Pins::VS1053_XDCS, Pins::VS1053_SD_CS};
        for(int pin : selects)
            pmDebugClass::DriveOutput(pin, true);

        pinMode(Pins::VS1053_DREQ, INPUT);
        SPI.begin(Pins::VS1053_CLK, Pins::VS1053_MISO, Pins::VS1053_MOSI);
    }

    uint16_t readVs1053Register(uint8_t reg)
    {
        SPI.beginTransaction(SPISettings(200000, MSBFIRST, SPI_MODE0));
        digitalWrite(Pins::VS1053_MP3_CS, LOW);
        SPI.transfer(VS1053_SCI_READ);
        SPI.transfer(reg);
        uint16_t value = SPI.transfer16(0xFFFF);
        digitalWrite(Pins::VS1053_MP3_CS, HIGH);
        SPI.endTransaction();
        return value;
    }

    String hexWord(uint16_t value)
    {
        char text[8];
        snprintf(text, sizeof(text), "0x%04X", value);
        return String(text);
    }

    bool readVs1053(pmDebug::Reading &reading)
    {
        // DREQ low: the chip is busy, in reset or not there
        if(digitalRead(Pins::VS1053_DREQ) == LOW)
            return false;

        uint16_t mode = readVs1053Register(VS1053_SCI_MODE);
        uint16_t status = readVs1053Register(VS1053_SCI_STATUS);
        uint16_t volume = readVs1053Register(VS1053_SCI_VOLUME);

        // Nothing drives the data line
        if(mode == 0xFFFF && status == 0xFFFF && volume == 0xFFFF)
            return false;

        uint8_t version = (status >> 4) & 0x0F;

        reading.Add("Chip version", String(version) + (version == 4 ? " (VS1053)" : ""));
        reading.Add("MODE", hexWord(mode));
        reading.Add("STATUS", hexWord(status));
        reading.Add("VOLUME", hexWord(volume) + (volume == 0xFFFF ? " (analog part off)" : ""));
        return true;
    }

    // The tuning meter sits between two outputs of the DAC. Both to the
    // middle, so that the needle rests and its slider starts from zero.
    void prepareMeters()
    {
        const int channels[] = {Meters::TUNING_ZERO_CHANNEL, Meters::TUNING_CHANNEL};
        for(int channel : channels)
        {
            uint8_t bytes[3];
            RadioLogic::Mcp4728MultiWrite((uint8_t)channel, Meters::TUNING_DAC_ZERO, bytes);

            Wire1.beginTransmission(I2CAddress::METER_DAC);
            Wire1.write(bytes, sizeof(bytes));
            Wire1.endTransmission();
        }
    }

    // The tuner answers only after a reset released it
    void prepareTuner()
    {
        pinMode(Pins::SI4735_RESET, OUTPUT);
        digitalWrite(Pins::SI4735_RESET, LOW);
        delay(10);
        digitalWrite(Pins::SI4735_RESET, HIGH);
        delay(10);
    }

    // With the radio switched off nobody looks after these two
    void safeState()
    {
        // Speaker relay off (it switches on with a low level)
        pmDebugClass::DriveOutput(Pins::SPEAKER_RELAIS, true);

        // Nobody watches the temperature of the rectifier: fan on
        pmDebugClass::DriveOutput(Pins::FAN, true);
    }

    // Pin labels of the port expanders start with P0

    void registerBus1(pmDebugClass &debug)
    {
        int bus1 = debug.AddI2CBus("Bus 1", Wire, Pins::I2C1_SDA, Pins::I2C1_SCL, Config::I2C1_FREQUENCY);

        debug.AddI2CDevice(bus1, I2CAddress::TUNER, "Si47xx", "Tuner", {}, prepareTuner);
        debug.AddI2CDevice(bus1, I2CAddress::CLOCK_BUTTONS, "PCF8574", "Uhrentasten (0 = gedrückt)",
                           {"Taste 1", "Taste 2", "Taste 3", "Taste 4", "Taste 5", "Taste 6", "Taste 7 (Debug-Modus)", "Taste 8 (Rettungsmodus)"});
        debug.AddI2CDevice(bus1, I2CAddress::CLOCK_DISPLAY, "PCF8574", "Uhren-Display (LCD)");

        // On the board of the RTC, not used by the radio. The EEPROM answers on
        // two addresses: its memory and its serial number.
        debug.AddI2CDevice(bus1, 0x57, "AT24C32", "EEPROM auf der Uhren-Platine (unbenutzt)");
        debug.AddI2CDevice(bus1, 0x5F, "AT24CS32", "Seriennummer des EEPROM (unbenutzt)");
        debug.AddI2CDevice(bus1, I2CAddress::POWER_SENSOR, "INA219", "Leistungsmessung");
        debug.AddI2CDevice(bus1, I2CAddress::REAL_TIME_CLOCK, "DS3231", "Uhr (RTC)");
        debug.AddI2CDevice(bus1, I2CAddress::TEMPERATURE_SENSOR, "BMP180", "Temperatur Gleichrichter");
    }

    void registerBus2(pmDebugClass &debug)
    {
        int bus2 = debug.AddI2CBus("Bus 2", Wire1, Pins::I2C2_SDA, Pins::I2C2_SCL, 100000);

        debug.AddI2CDevice(bus2, I2CAddress::PRESELECT_LEDS, "PCF8574", "Stationstasten-LEDs",
                           {"LED 1", "LED 2", "LED 3", "LED 4", "LED 5", "LED 6", "LED 7", "LED 8"});
        debug.AddI2CDevice(bus2, I2CAddress::TUNER_BUTTONS, "PCF8574", "Tunertasten (0 = gedrückt)",
                           {"Speichern", "Schritt -", "Sprung -", "Suche -", "Stopp", "Suche +", "Sprung +", "Schritt +"});
        debug.AddI2CDevice(bus2, I2CAddress::PRESELECT_BUTTONS, "PCF8574", "Stationstasten (0 = gedrückt)",
                           {"Station 1", "Station 2", "Station 3", "Station 4", "Station 5", "Station 6", "Station 7", "Station 8"});
        debug.AddI2CDevice(bus2, I2CAddress::CHANNEL_RELAIS, "PCF8574", "Kanalrelais (0 = an)",
                           {"Kanal 1", "Kanal 1", "Kanal 2", "Kanal 2", "Kanal 3", "Kanal 3", "Antenne", "frei"});
        debug.SetOutputs(bus2, I2CAddress::PRESELECT_LEDS, 0xFF);
        debug.SetOutputs(bus2, I2CAddress::CHANNEL_RELAIS, 0xFF);
        debug.AddI2CDevice(bus2, I2CAddress::CHANNEL_BUTTONS, "PCF8574", "Kanaltasten (0 = gedrückt)",
                           {"Kanal 1", "Kanal 2", "Kanal 3", "Kanal 4", "Kanal 5", "Kanal 6", "Kanal 7", "Kanal 8"});

        // The radio finds the DAC on either bus (see SetupMeters), it is wired to
        // bus 2. Moved to bus 1 it shows up there as "not registered".
        const char *meters[4] = {"unbenutzt", "unbenutzt", "unbenutzt", "unbenutzt"};
        meters[Meters::SIGNAL_CHANNEL] = "Signal, links";
        meters[Meters::FREQUENCY_CHANNEL] = "Frequenz, rechts";
        meters[Meters::TUNING_CHANNEL] = "Abstimmung, Mitte";
        meters[Meters::TUNING_ZERO_CHANNEL] = "Nullpunkt Abstimmung";
        debug.AddI2CDevice(bus2, I2CAddress::METER_DAC, "MCP4728",
                           "Zeigerinstrumente", {meters[0], meters[1], meters[2], meters[3]}, prepareMeters);
    }

    void registerSpiDevices(pmDebugClass &debug)
    {
        debug.AddSpiDevice("VS1053 (MP3-Decoder)", Pins::VS1053_CLK, Pins::VS1053_MISO, Pins::VS1053_MOSI, Pins::VS1053_MP3_CS,
                           {{"XDCS", Pins::VS1053_XDCS}, {"SD-CS", Pins::VS1053_SD_CS}, {"DREQ", Pins::VS1053_DREQ}, {"RESET", Pins::VS1053_RESET}},
                           false, prepareVs1053, readVs1053, false);

        // Write only, there is nothing to read back
        debug.AddSpiDevice("Frequenzanzeige (MAX7219)", Pins::FREQ_DISPLAY_CLOCK, -1, Pins::FREQ_DISPLAY_DATA, Pins::FREQ_DISPLAY_CS,
                           {}, true);
    }

    void namePins(pmDebugClass &debug)
    {
        debug.NamePin(Pins::I2C1_SDA, "I2C Bus 1 SDA");
        debug.NamePin(Pins::I2C1_SCL, "I2C Bus 1 SCL");
        debug.NamePin(Pins::I2C2_SDA, "I2C Bus 2 SDA");
        debug.NamePin(Pins::I2C2_SCL, "I2C Bus 2 SCL");

        // The module's octal PSRAM hangs on these, whether the firmware uses it
        // or not. The chip does not report them as reserved.
        for(int pin = 33; pin <= 37; pin++)
            debug.NamePin(pin, "PSRAM (Modul)", true);

        // Never switched from the page
        debug.NamePin(Pins::SPEAKER_RELAIS, "Lautsprecher-Relais", true);
        debug.NamePin(Pins::FAN, "Lüfter", true);

        debug.NamePin(Pins::VS1053_CLK, "VS1053 CLK");
        debug.NamePin(Pins::VS1053_MISO, "VS1053 MISO");
        debug.NamePin(Pins::VS1053_MOSI, "VS1053 MOSI");
        debug.NamePin(Pins::VS1053_XDCS, "VS1053 XDCS");
        debug.NamePin(Pins::VS1053_SD_CS, "VS1053 SD-CS");
        debug.NamePin(Pins::VS1053_MP3_CS, "VS1053 CS");
        debug.NamePin(Pins::VS1053_DREQ, "VS1053 DREQ");

        // Belongs to the tuner: not switched by hand
        debug.NamePin(Pins::SI4735_RESET, "Tuner Reset", true);

        debug.NamePin(Pins::FREQ_DISPLAY_CLOCK, "Frequenzanzeige CLK");
        debug.NamePin(Pins::FREQ_DISPLAY_DATA, "Frequenzanzeige DATA");
        debug.NamePin(Pins::FREQ_DISPLAY_CS, "Frequenzanzeige CS");

        // Contacts to ground: as outputs driven high they would be shorted
        debug.NamePin(Pins::ROTARY_CW, "Drehgeber CW", true);
        debug.NamePin(Pins::ROTARY_CCW, "Drehgeber CCW", true);
        debug.NamePin(Pins::ROTARY_SWITCH, "Drehgeber Taster", true);
    }
}

void RegisterDebugHardware()
{
    auto &debug = pmCommonLib.Debug;

    // main.cpp checks Debug.Active() and leaves the radio off then
    debug.EnableDebugMode();
    debug.SetSafeState(safeState);

    registerBus1(debug);
    registerBus2(debug);
    registerSpiDevices(debug);
    namePins(debug);
}

// --- Debug switch: clock button 7 latches and chooses debug mode -------------

namespace
{
    // How long the button has to stay in its new position before the radio restarts
    const uint32_t SwitchHoldMs = 1000;
    const uint32_t SwitchPollMs = 250;

    RadioLogic::ModeSwitch *_modeSwitch = nullptr;
    uint32_t _lastSwitchPoll = 0;

    // Port of the clock button expander, read without its driver: this runs
    // before anything of the radio is set up, and next to the debug page.
    bool readClockButtonPort(uint8_t &port)
    {
        if(Wire.requestFrom((uint8_t)I2CAddress::CLOCK_BUTTONS, (uint8_t)1) != 1)
            return false;

        port = Wire.read();
        return true;
    }

    bool debugSwitchOn(bool &readOk)
    {
        uint8_t port = 0xFF;
        readOk = readClockButtonPort(port);
        return RadioLogic::DebugSwitchOn(readOk, port);
    }
}

void SetupDebugSwitch()
{
    Wire.begin(Pins::I2C1_SDA, Pins::I2C1_SCL, Config::I2C1_FREQUENCY);

    // All pins of the expander are button inputs. Somebody may have set one
    // low on the debug page before the restart; that would read as "pressed".
    Wire.beginTransmission((uint8_t)I2CAddress::CLOCK_BUTTONS);
    Wire.write(0xFF);
    Wire.endTransmission();

    // Two looks, so that a button on its way does not decide the start
    bool firstOk = false, secondOk = false;
    bool first = debugSwitchOn(firstOk);
    delay(30);
    bool second = debugSwitchOn(secondOk);

    bool on = first && second;
    if(on)
    {
        pmLogging.LogLn("Clock button 7 is latched: debug mode");
        pmCommonLib.Debug.ForceDebugMode("clock button 7");
    }

    _modeSwitch = new RadioLogic::ModeSwitch(on, SwitchHoldMs);
    _lastSwitchPoll = millis();
}

void WatchDebugSwitch()
{
    if(_modeSwitch == nullptr)
        return;

    uint32_t now = millis();
    if(now - _lastSwitchPoll < SwitchPollMs)
        return;
    _lastSwitchPoll = now;

    // Rescue mode and a running firmware update are never interrupted
    if(pmCommonLib.OTAHandler.OTAOnly)
        return;

    bool readOk = false;
    bool on = debugSwitchOn(readOk);

    if(!_modeSwitch->Update(readOk, on, now))
        return;

    pmLogging.LogLn(on ? "Clock button 7 latched: restarting in debug mode"
                       : "Clock button 7 released: restarting in normal operation");
    delay(100);
    ESP.restart();
}

#else

void RegisterDebugHardware()
{
}

void SetupDebugSwitch()
{
}

void WatchDebugSwitch()
{
}

#endif
