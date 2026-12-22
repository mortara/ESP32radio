#include "radio.hpp"
#include "auxplayer.hpp"
#include "clock_display.hpp"
#include "dacindicator.hpp"
#include "pins.h"
#include "power_sensor.hpp"
#include "rotary_encoder.hpp"
#include "taskqueue.hpp"
#include "temperature_sensor.hpp"
#include "tunerbuttons.hpp"
#include "vs1053.hpp"
#include "webui.hpp"
#include <sys/time.h>

namespace
{
    // Clock button that starts the rescue mode while held down at power on
    const int RescueButton = 8;

    // If a firmware update takes longer than this it has failed
    const unsigned long OtaTimeoutMs = 10UL * 60UL * 1000UL;

    const unsigned long DisplayIntervalMs = 100UL;
    const unsigned long SecondMs = 1000UL;
}

// ---------------------------------------------------------------------------
// Start
// ---------------------------------------------------------------------------

void Radio::beginTasks()
{
    NetworkTask::Hooks hooks;

    // Commands typed into the web console are executed by the main loop. In
    // debug mode there is nothing they could operate.
    hooks.onCommand = [this](Command cmd) {
        if(!_debugMode)
            UiQueue.Post([this, cmd]() { ExecuteCommand(cmd); });
    };

    // The RTC sits on the I2C bus, which belongs to the main loop
    hooks.onTimeSync = [this]() {
        UiQueue.Post([this]() {
            if(_clock != nullptr)
                _clock->SetFromSystemTime();
        });
    };

    hooks.streaming = [this]() { return _currentInput == Input::Internet; };

    _network.Start(hooks);
}

void Radio::Setup()
{
    /*
        I2C addresses: see I2CAddress in pins.h

        Wire 1: ClockButtons, Si4735 (0x11), ClockDisplay, INA219, BMP180, RTC (0x68)
        Wire 2: PreselectLeds, TunerButtons, PreselectButtons, ChannelSwitch relais, ChannelButtons
    */

    UiQueue.Begin(32);
    NetQueue.Begin(32);

    Wire.begin(Pins::I2C1_SDA, Pins::I2C1_SCL, Config::I2C1_FREQUENCY);

    pmCommonLib.MQTTConnector.ConfigureCallback(mqttCallback);

    _clockButtons = new ClockButtons(&Wire, I2CAddress::CLOCK_BUTTONS);
    delay(100);

    // Rescue mode: with the button held down at power on, only WiFi and OTA
    // are started so that a broken firmware can be replaced.
    if(_clockButtons->ReadButton() == RescueButton)
    {
        pmLogging.LogLn("Clock button 8 pressed: OTA only mode");
        OTAOnly = true;
        beginTasks();
        return;
    }

    setupPlayers();
    setupFrontPanel();

    ClockDisplay.DisplayText("Fertig!", 0);

    _lastMQTTUpdate = _lastSecondTick = _lastDisplayUpdate = millis();

    _fan.Begin(Pins::FAN);

    // Routes have to be in place before the network task starts the server
    WebUi::Begin();

    beginTasks();

    pmLogging.LogLn("Radio setup complete!");
    _setupDone = true;
}

// Displays, relais and the audio sources
void Radio::setupPlayers()
{
    _spk = new Speaker(Pins::SPEAKER_RELAIS);

    _freq_display = new FrequencyDisplay();
    ClockDisplay.StartUp(I2CAddress::CLOCK_DISPLAY);
    ClockDisplay.DisplayText("Starte I2C Bus 2 ...", 0);

    // The second bus of the chip. Wire1 instead of an object of our own, so
    // that the debug page can be told about it before this setup runs.
    _i2cwire = &Wire1;
    _i2cwire->begin(Pins::I2C2_SDA, Pins::I2C2_SCL);

    _preselectLeds = new PreselectLeds(_i2cwire, I2CAddress::PRESELECT_LEDS);
    _preselectLeds->Show(0);

    ClockDisplay.DisplayText("Starte RTC ...", 0);
    _clock = new Clock(Wire);

    ClockDisplay.DisplayText("Starte Kanalrelais ...", 0);
    _channel = new ChannelSwitch(_i2cwire, I2CAddress::CHANNEL_RELAIS);

    SetupMeters(&Wire, _i2cwire);

    ClockDisplay.DisplayText("Starte VS1053 ...", 0);
    MP3Player.Setup();

    RotaryEncoder.Setup(Pins::ROTARY_CW, Pins::ROTARY_CCW, Pins::ROTARY_SWITCH);

    ClockDisplay.DisplayText("Starte Si4735 ...", 0);
    _fmtuner = new FMTuner4735();

    ClockDisplay.DisplayText("Starte Internetradio ...", 0);
    _inetRadio = new InternetRadio();
}

// Buttons and sensors
void Radio::setupFrontPanel()
{
    ClockDisplay.DisplayText("Starte Frontelemente ...", 0);
    TunerButtons.Setup(_i2cwire, I2CAddress::TUNER_BUTTONS);
    _preselectButtons = new PreselectButtons(_i2cwire, I2CAddress::PRESELECT_BUTTONS);
    _channelButtons = new ChannelButtons(_i2cwire, I2CAddress::CHANNEL_BUTTONS);

    ClockDisplay.DisplayText("Starte Sensoren ...", 0);
    TemperatureSensor1.Begin(I2CAddress::TEMPERATURE_SENSOR);
    PowerSensor.Begin(I2CAddress::POWER_SENSOR);
}

// Start in debug mode: none of the radio's hardware is set up, only the
// network runs, so that the debug page of the library can be reached.
void Radio::SetupDebugMode()
{
    _debugMode = true;

    UiQueue.Begin(32);
    NetQueue.Begin(32);

    beginTasks();

    // Both displays keep what they showed before the restart, as if a station
    // was playing. Say what is going on, once; after that they are left alone.
    // The frequency display draws in its Loop(), see Radio::Loop().
    _freq_display = new FrequencyDisplay();
    _freq_display->DisplayText("DEBUG", 0);

    ClockDisplay.StartUp(I2CAddress::CLOCK_DISPLAY);
    ClockDisplay.DisplayText("Debug-Modus", 0);
    ClockDisplay.DisplayText("Radio ist aus", 1);

    pmLogging.LogLn("Debug mode: radio is off, see /config/debug.html");
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

void Radio::Loop()
{
    // Work handed over by the other tasks
    UiQueue.Drain();

    // Draws "DEBUG" once, then has nothing to do
    if(_debugMode && _freq_display != nullptr)
        _freq_display->Loop();

    if(!operational() || updateInProgress())
    {
        delay(20);
        return;
    }

#ifdef PMCOMMONLIB_HAS_DEBUG
    // The debug page reads devices from here, the task the buses belong to.
    // It does nothing as long as nobody has the page open.
    pmCommonLib.Debug.Loop();
#endif

    readInputs();

    if(_player != nullptr)
        _player->Loop();

    finishBandScan();
    takeRdsTime();

    unsigned long now = millis();
    updateDisplays(now);

    if(now - _lastSecondTick > SecondMs)
    {
        _lastSecondTick = now;
        secondTick();
        updateMqtt(now);
    }

    updateWeb(now);

    // Let lower priority tasks run
    delay(1);
}

// True while a firmware update is being received: everything else stands still
bool Radio::updateInProgress()
{
    if(!pmCommonLib.OTAHandler.OTAOnly)
        return false;

    if(!_otaActive)
    {
        _otaActive = true;
        _otaStartedAt = millis();

        pmLogging.LogLn("OTA update started, stopping playback");
        if(_player != nullptr)
            _player->Stop();
        _spk->TurnOff();

        ClockDisplay.DisplayText("Firmware update", 0);
        _freq_display->DisplayText("UPDATE", 0);
        _freq_display->Loop();
    }

    // The update restarts the device when done. If it failed, restart as well.
    if(millis() - _otaStartedAt > OtaTimeoutMs)
        ESP.restart();

    return true;
}

// Executes the input from the serial console and the front panel. If there is
// more than one at the same time, the last one counts.
void Radio::readInputs()
{
    RotaryEncoder.Loop();

    Command cmd = Command::None;

    if(Serial.available())
        cmd = CommandFromChar((char)Serial.read());

    int channelButton = _channelButtons->Loop();
    if(channelButton != 0)
    {
        pmLogging.LogLn("Channel button pressed: " + String(channelButton));
        cmd = InputCommand((uint8_t)channelButton);
    }

    int presetButton = _preselectButtons->Loop();
    if(presetButton != 0)
    {
        pmLogging.LogLn("Preselect button pressed: " + String(presetButton));
        cmd = PresetCommand((uint8_t)(presetButton - 1));
    }

    Command tunerCommand = TunerButtons.Loop();
    if(tunerCommand != Command::None)
        cmd = tunerCommand;

    // The clock buttons have no function yet
    _clockButtons->Loop();

    ExecuteCommand(cmd);
}

// A band scan has ended: back to what was playing before, unless somebody
// ended it by operating the radio
void Radio::finishBandScan()
{
    const BandScanner &scanner = _fmtuner->Scanner();
    if(!_scanActive || scanner.Running())
        return;

    _scanActive = false;
    if(scanner.LastEnd() != BandScanner::End::Interrupted)
        switchInput(_scanReturnInput);
}

// Without internet time the clock is set by the time signal of an FM station
void Radio::takeRdsTime()
{
    time_t rdsTime;
    if(_player != _fmtuner || !_fmtuner->TakeRdsTime(rdsTime) || Clock::SystemTimeValid())
        return;

    struct timeval tv = {rdsTime, 0};
    settimeofday(&tv, nullptr);

    pmLogging.LogLn("Clock set by RDS");
    _clock->SetFromSystemTime();
}

void Radio::updateDisplays(unsigned long now)
{
    if(_player != nullptr && now - _lastDisplayUpdate > DisplayIntervalMs)
    {
        _lastDisplayUpdate = now;

        _clockDisplayText0 = _player->GetClockDisplayText();
        _frequencyDisplayText = _player->GetFreqDisplayText();

        ClockDisplay.DisplayText(_clockDisplayText0, 0);
        _freq_display->DisplayText(_frequencyDisplayText, _player->FreqDisplayFont());
    }

    _freq_display->Loop();
    ClockDisplay.Loop();
}

// Things that only need to happen once per second
void Radio::secondTick()
{
    TemperatureSensor1.Loop();
    PowerSensor.Loop();
    controlFan();

    _clockDisplayText1 = _clock->GetDateTimeString(false);
    ClockDisplay.DisplayText(_clockDisplayText1, 1);
}

void Radio::controlFan()
{
    if(TemperatureSensor1.IsActive())
    {
        float temperature = TemperatureSensor1.GetLastTemperatureReading();

        if(temperature > Config::FAN_ON_TEMPERATURE)
            _fan.StartFan();
        else if(temperature < Config::FAN_OFF_TEMPERATURE)
            _fan.StopFan();
        return;
    }

    // Without a temperature reading the fan runs, to be on the safe side
    if(!_fanFailsafe)
    {
        pmLogging.LogLn("No temperature sensor: fan stays on");
        _fan.StartFan();
        _fanFailsafe = true;
    }
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

// See commands.hpp for the list of commands
void Radio::ExecuteCommand(Command cmd)
{
    if(cmd == Command::None)
        return;

    pmLogging.LogLn("Executing command: " + String(static_cast<char>(cmd)));

    if(executeSystemCommand(cmd) || !operational())
        return;

    if(IsInputCommand(cmd))
        switchInput(static_cast<Input>(InputNumber(cmd)));
    else if(IsPresetCommand(cmd))
        selectPreset(PresetIndex(cmd));
    else if(!executeInfoCommand(cmd) && !executeDeviceCommand(cmd) && _player != nullptr)
        // Tuning, seek and volume belong to the active source only
        _player->HandleCommand(cmd);
}

// These work in every state, also in OTA only mode. False for other commands.
bool Radio::executeSystemCommand(Command cmd)
{
    switch(cmd)
    {
        case Command::Restart:
            ESP.restart();
            return true;
        case Command::WifiConnect:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.Connect(); });
            return true;
        case Command::WifiDisconnect:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.Disconnect(); });
            return true;
        case Command::WifiInfo:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.DisplayInfo(); });
            return true;
        case Command::LoopTimeInfo:
            pmLogging.LogLn("loop: Avg. " + String(LoopTime) + " ms");
            return true;
        default:
            return false;
    }
}

// Diagnostics. False for other commands.
bool Radio::executeInfoCommand(Command cmd)
{
    switch(cmd)
    {
        case Command::SensorInfo:
            DisplayMeterInfo();
            PowerSensor.DisplayInfo();
            TemperatureSensor1.DisplayInfo();
            return true;
        case Command::DeviceInfo:
            _clockButtons->DisplayInfo();
            _clock->DisplayInfo();
            _fmtuner->DisplayInfo();
            _inetRadio->DisplayInfo();
            MP3Player.DisplayInfo();
            return true;
        case Command::ScanI2C:
            scanI2C();
            return true;
        case Command::MeterTest:
            MeterTestNext();
            return true;
        default:
            return false;
    }
}

// Devices that do not depend on the source. False for other commands.
bool Radio::executeDeviceCommand(Command cmd)
{
    switch(cmd)
    {
        case Command::SyncTime:
            pmLogging.LogLn("Time sync requested");
            _network.RequestTimeSync();
            return true;
        case Command::PowerSaveMore:
            enterPowerSaveLevel(_powerSaveLevel + 1);
            return true;
        case Command::PowerSaveLess:
            enterPowerSaveLevel(_powerSaveLevel - 1);
            return true;
        case Command::SpeakerToggle:
            _spk->Toggle();
            return true;
        case Command::FanOn:
            _fan.StartFan();
            return true;
        case Command::FanOff:
            _fan.StopFan();
            return true;
        default:
            return false;
    }
}

void Radio::selectPreset(uint8_t preset)
{
    if(!hasPresets())
        return;

    pmLogging.LogLn("Switch to preset: " + String(preset + 1));
    _player->SwitchPreset(preset);
    _currentPreset = preset;
    updatePresetLed();
}

void Radio::updatePresetLed()
{
    if(hasPresets() && _powerSaveLevel < MaxPowerSaveLevel)
        _preselectLeds->Show(_currentPreset);
    else
        _preselectLeds->AllOff();
}

// 0: everything on, 1: clock display off, 2: both displays off, sound stays on
void Radio::enterPowerSaveLevel(int level)
{
    _powerSaveLevel = RadioLogic::ClampInt(level, 0, MaxPowerSaveLevel);

    pmLogging.LogLn("Entering powersaving mode " + String(_powerSaveLevel));

    _freq_display->TurnOnOff(_powerSaveLevel < 2);
    ClockDisplay.TurnOnOff(_powerSaveLevel < 1);

    updatePresetLed();
}

// Lists the devices answering on both I2C buses
void Radio::scanI2C()
{
    TwoWire *buses[2] = {&Wire, _i2cwire};

    for(int bus = 0; bus < 2; bus++)
    {
        pmLogging.LogLn("Scanning I2C bus " + String(bus + 1) + " ...");

        int found = 0;
        for(uint8_t address = 0x08; address < 0x78; address++)
        {
            buses[bus]->beginTransmission(address);
            if(buses[bus]->endTransmission() == 0)
            {
                pmLogging.LogLn("  device at 0x" + String(address, HEX));
                found++;
            }
        }

        pmLogging.LogLn("  " + String(found) + " devices");
    }
}

// ---------------------------------------------------------------------------
// Inputs
// ---------------------------------------------------------------------------

void Radio::switchInput(Input input)
{
    if(input == _currentInput || input == Input::None)
        return;

    pmLogging.LogLn("Switch Input to  " + String((int)input));

    // The wire antenna is for shortwave only, the ferrite rod serves LW and MW.
    // Switched before the band, so the chip tunes with the right antenna.
    _channel->SetAntenna(input >= Input::SW1 && input <= Input::SW3);

    Player *player = _fmtuner;
    Output output = Output::Si47xx;

    if(input == Input::Aux)
    {
        player = &AuxPlayer;
        output = Output::Aux;
    }
    else if(input == Input::Internet)
    {
        player = _inetRadio;
        output = Output::Vs1053;
    }
    else
    {
        // The input buttons LW .. FM select the band of the tuner
        _fmtuner->SelectBand((uint8_t)input - (uint8_t)Input::LW);
    }

    switchPlayer(player);
    _currentPreset = _player->CurrentPreset();
    updatePresetLed();

    switchOutput(output);
    _currentInput = input;

    pmLogging.LogLn("Input switch done!");
}

void Radio::switchPlayer(Player *player)
{
    if(player == _player)
        return;

    if(_player != nullptr)
    {
        pmLogging.LogLn("Stopping old player");
        _player->Stop();
    }

    pmLogging.LogLn("Starting new player");
    _player = player;
    _player->Start();
}

// Silent while the relais switch
void Radio::switchOutput(Output output)
{
    if(output == _currentOutput)
        return;

    _spk->TurnOff();
    _channel->SetChannel((uint8_t)output);
    _currentOutput = output;
    _spk->TurnOn();
}

Radio _radio;
