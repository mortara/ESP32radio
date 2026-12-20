#include "radio.hpp"

// ---------------------------------------------------------------------------
// Network task: WiFi, MQTT, OTA, web server, downloads
// ---------------------------------------------------------------------------

void Radio::netTaskEntry(void *self)
{
    static_cast<Radio *>(self)->netTask();
}

void Radio::startNetTask()
{
    Serial.println("Starting network task...");

    xTaskCreatePinnedToCore(
        netTaskEntry, /* Function to implement the task */
        "Network",    /* Name of the task */
        16384,        /* Stack size in bytes */
        this,         /* Task input parameter */
        1,            /* Priority of the task */
        &_netTask,    /* Task handle. */
        0);           /* Core where the task should run */
}

void Radio::netTask()
{
    pmCommonLib.Start();

    for(;;)
    {
        pmCommonLib.Loop();
        Mqtt::NetLoop();
        NetQueue.Drain();

        // Commands typed into the web console are executed by the main loop
        char ch = pmCommonLib.WebSerial.GetInput();
        Command cmd = CommandFromChar(ch);
        if(cmd != Command::None && !_debugMode)
            UiQueue.Post([this, cmd]() { ExecuteCommand(cmd); });

        netTimeSync();
        netWifiPowerSave();

        delay(10);
    }
}

// The library connects with modem sleep off, because a sleeping receiver can
// miss the handshake. Once the connection stands, sleep is switched on unless
// something needs the full data rate.
void Radio::netWifiPowerSave()
{
    unsigned long now = millis();
    if(now - _lastWifiSleepCheck < 1000UL)
        return;
    _lastWifiSleepCheck = now;

    if(WiFi.status() != WL_CONNECTED)
    {
        _wifiWasUp = false;
        return;
    }

    if(!_wifiWasUp)
    {
        _wifiWasUp = true;
        _wifiUpSince = now;
    }

    // Let the connection settle first
    if(now - _wifiUpSince < 5000UL)
        return;

    bool streaming = _currentInput == INPUT_INET;
    bool want = Config::WIFI_MODEM_SLEEP
             && (!streaming || Config::WIFI_MODEM_SLEEP_WHILE_STREAMING)
             && !pmCommonLib.OTAHandler.OTAOnly;

    // Ask the driver instead of remembering: a reconnect resets the mode
    bool sleeping = WiFi.getSleep() != WIFI_PS_NONE;
    if(want == sleeping)
        return;

    WiFi.setSleep(want);
    pmLogging.LogLn(want ? "WiFi modem sleep on" : "WiFi modem sleep off");
}

// Keeps the RTC in step with internet time: after boot, once a day and on request
void Radio::netTimeSync()
{
    if(WiFi.status() != WL_CONNECTED)
        return;

    if(!_ntpStarted)
    {
        Clock::StartNTP();
        _ntpStarted = true;
    }

    if(!Clock::SystemTimeValid())
        return;

    unsigned long now = millis();
    if(_timeSyncRequested || now - _lastRtcSync > 24UL * 60UL * 60UL * 1000UL)
    {
        _timeSyncRequested = false;
        _lastRtcSync = now;

        // The RTC sits on the I2C bus, which belongs to the main loop
        UiQueue.Post([this]() {
            if(_clock != nullptr)
                _clock->SetFromSystemTime();
        });
    }
}

// Called by the MQTT client inside the network task
void Radio::mqttCallback(char *topic, uint8_t *payload, unsigned int length)
{
    // All commands are short, anything else is not for us
    if(topic == nullptr || payload == nullptr || length == 0 || length > 128)
        return;

    String topicstr = String(topic);
    String msg;
    msg.reserve(length);
    for(unsigned int i = 0; i < length; i++)
        msg += (char)payload[i];

    UiQueue.Post([topicstr, msg]() { _radio.handleMqttMessage(topicstr, msg); });
}

// ---------------------------------------------------------------------------
// Main loop task
// ---------------------------------------------------------------------------

void Radio::handleMqttMessage(const String &topic, const String &msg)
{
    pmLogging.LogLn(topic + ": " + msg);

    if(OTAOnly || !setupdone)
        return;

    const String device = Config::DEVICE_NAME;

    if(topic == "homeassistant/select/" + device + "_Radio/Preset")
    {
        Command cmd = CommandFromChar(msg[0]);
        if(msg.length() == 1 && IsPresetCommand(cmd))
            ExecuteCommand(cmd);
    }
    else if(topic == "homeassistant/select/" + device + "_Internetradio/Country")
    {
        _inetRadio->SetSeekCountry(msg);
    }
    else if(topic == "homeassistant/select/" + device + "_Internetradio/Category")
    {
        _inetRadio->SetSeekCategory(msg);
    }
    else if(topic == "homeassistant/select/" + device + "_Internetradio/SeekStation")
    {
        if(_player == _inetRadio)
            _inetRadio->SetStation(msg);
    }
    else if(topic == "homeassistant/button/" + device + "_SI4735/StartSeek" && msg == "PRESS")
    {
        if(_player == _fmtuner)
            ExecuteCommand(Command::SeekUp);
    }
    else if(topic == "homeassistant/button/" + device + "_SI4735/StopSeek" && msg == "PRESS")
    {
        if(_player == _fmtuner)
            ExecuteCommand(Command::SeekStop);
    }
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

    // Rescue mode: with clock button 8 held down at power on, only WiFi and
    // OTA are started so that a broken firmware can be replaced.
    if(_clockButtons->ReadButton() == 8)
    {
        pmLogging.LogLn("Clock button 8 pressed: OTA only mode");
        OTAOnly = true;
        startNetTask();
        return;
    }

    _spk = new Speaker(Pins::SPEAKER_RELAIS);

    _freq_display = new FrequencyDisplay();
    ClockDisplay.StartUp(I2CAddress::CLOCK_DISPLAY);
    ClockDisplay.DisplayText("Starte I2C Bus 2 ...",0);

    // The second bus of the chip. Wire1 instead of an object of our own, so
    // that the debug page can be told about it before this setup runs.
    _i2cwire = &Wire1;
    _i2cwire->begin(Pins::I2C2_SDA, Pins::I2C2_SCL);

    _preselectLeds  = new PreselectLeds(_i2cwire, I2CAddress::PRESELECT_LEDS);
    _preselectLeds->SetLed(0);

    ClockDisplay.DisplayText("Starte RTC ...",0);
    _clock = new Clock(Wire);

    ClockDisplay.DisplayText("Starte Kanalrelais ...",0);
    _channel = new ChannelSwitch(_i2cwire, I2CAddress::CHANNEL_RELAIS);

    SetupMeters(&Wire, _i2cwire);

    ClockDisplay.DisplayText("Starte VS1053 ...",0);
    MP3Player.Setup();

    RotaryEncoder.Setup(Pins::ROTARY_CW, Pins::ROTARY_CCW, Pins::ROTARY_SWITCH);

    ClockDisplay.DisplayText("Starte Si4735 ...",0);
    _fmtuner = new FMTuner4735();

    ClockDisplay.DisplayText("Starte Internetradio ...",0);
    _inetRadio = new InternetRadio();

    ClockDisplay.DisplayText("Starte Frontelemente ...",0);
    TunerButtons.Setup(_i2cwire, I2CAddress::TUNER_BUTTONS);
    _preselectButtons = new PreselectButtons(_i2cwire, I2CAddress::PRESELECT_BUTTONS);
    _channelButtons = new ChannelButtons(_i2cwire, I2CAddress::CHANNEL_BUTTONS);

    ClockDisplay.DisplayText("Starte Sensoren ...",0);
    TemperatureSensor1.Begin(I2CAddress::TEMPERATURE_SENSOR);
    PowerSensor.Begin(I2CAddress::POWER_SENSOR);

    ClockDisplay.DisplayText("Fertig!",0);

    _lastMQTTUpdate = _lastClockUpdate = _lastDisplayUpdate = millis();

    pwmFan1.Begin(Pins::FAN);

    // Routes have to be in place before the network task starts the server
    WebUi::Begin();

    startNetTask();

    pmLogging.LogLn("Radio setup complete!");
    setupdone = true;
}

// Start in debug mode: none of the radio's hardware is set up, only the
// network runs, so that the debug page of the library can be reached.
void Radio::SetupDebugMode()
{
    _debugMode = true;

    UiQueue.Begin(32);
    NetQueue.Begin(32);

    startNetTask();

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

void Radio::ShowPercentage(int value, int max)
{
    if(_preselectLeds != nullptr)
        _preselectLeds->ShowPercentage(value, max);
}

void Radio::Stop()
{
    if(_spk != nullptr)
        _spk->TurnOff();
}

void Radio::Start()
{
    if(_spk != nullptr)
        _spk->TurnOn();
}

void Radio::updatePresetLed()
{
    if(_player != nullptr && _player->HasPresets() && _powersavemode < 2)
        _preselectLeds->SetLed(_currentPreset);
    else
        _preselectLeds->SetLed(99);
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

// See commands.hpp for the list of commands
void Radio::ExecuteCommand(Command cmd)
{
    if(cmd == Command::None)
        return;

    pmLogging.LogLn("Executing command: " + String(static_cast<char>(cmd)));

    // These work in every state, also in OTA only mode
    switch(cmd)
    {
        case Command::Restart:
            ESP.restart();
            return;
        case Command::WifiConnect:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.Connect(); });
            return;
        case Command::WifiDisconnect:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.Disconnect(); });
            return;
        case Command::WifiInfo:
            NetQueue.Post([]() { pmCommonLib.WiFiManager.DisplayInfo(); });
            return;
        case Command::LoopTimeInfo:
            pmLogging.LogLn("loop: Avg. " + String(LoopTime) + " ms");
            return;
        default:
            break;
    }

    if(OTAOnly || !setupdone)
        return;

    switch(cmd)
    {
        case Command::InputLW:
            SwitchInput(INPUT_LW);
            break;
        case Command::InputMW:
            SwitchInput(INPUT_MW);
            break;
        case Command::InputSW1:
            SwitchInput(INPUT_SW1);
            break;
        case Command::InputSW2:
            SwitchInput(INPUT_SW2);
            break;
        case Command::InputSW3:
            SwitchInput(INPUT_SW3);
            break;
        case Command::InputFM:
            SwitchInput(INPUT_FM);
            break;
        case Command::InputAux:
            SwitchInput(INPUT_AUX);
            break;
        case Command::InputInternet:
            SwitchInput(INPUT_INET);
            break;
        case Command::SensorInfo:
            DisplayMeterInfo();
            PowerSensor.DisplayInfo();
            TemperatureSensor1.DisplayInfo();
            break;
        case Command::DeviceInfo:
            _clockButtons->DisplayInfo();
            _clock->DisplayInfo();
            _fmtuner->DisplayInfo();
            _inetRadio->DisplayInfo();
            MP3Player.DisplayInfo();
            break;
        case Command::ScanI2C:
            scanI2C();
            break;
        case Command::MeterTest:
            MeterTestNext();
            break;
        case Command::SyncTime:
            pmLogging.LogLn("Time sync requested");
            _timeSyncRequested = true;
            break;
        case Command::PowerSaveMore:
            EnterPowerSaveMode(_powersavemode + 1);
            break;
        case Command::PowerSaveLess:
            EnterPowerSaveMode(_powersavemode - 1);
            break;
        case Command::SpeakerToggle:
            _spk->Toggle();
            break;
        case Command::FanOn:
            pwmFan1.StartFan();
            break;
        case Command::FanOff:
            pwmFan1.StopFan();
            break;
        default:
            if(IsPresetCommand(cmd))
            {
                if(_player != nullptr && _player->HasPresets())
                {
                    uint8_t preset = PresetIndex(cmd);
                    pmLogging.LogLn("Switch to preset: " + String(preset + 1));
                    _player->SwitchPreset(preset);
                    _currentPreset = preset;
                    updatePresetLed();
                }
            }
            else if(_player != nullptr)
            {
                // Tuning, seek and volume belong to the active source only
                _player->HandleCommand(cmd);
            }
            break;
    }
}

// Runs in the network task
bool Radio::setupMQTT()
{
    pmLogging.LogLn("Setting up MQTT client");

    if(!pmCommonLib.MQTTConnector.SetupSensor("Input","Radio", "", ""))
    {
        pmLogging.LogLn("Unable to setup MQTT client");
        return false;
    }

    pmCommonLib.MQTTConnector.SetupSelect("Preset", "Radio", "", "mdi:radio", std::vector<String>({"1","2","3","4","5","6","7","8"}));
    pmCommonLib.MQTTConnector.SetupSensor("DateTime", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FreeHeap", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FreePSRAM", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FreeSketchSpace", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("ChipCores", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("CPUFreqpCores", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("ChipModel", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FlashSize", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FlashMode", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FrequencyDisplay", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("ClockDisplay1", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("ClockDisplay2", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("UpTime",  "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("LoopTime", "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("PowerSaveMode",  "Radio", "", "");
    pmCommonLib.MQTTConnector.SetupSensor("FanRunning", "Radio", "", "");
    pmLogging.LogLn("mqtt setup done!");

    return true;
}

void Radio::sendMQTTState()
{
    JsonDocument payload;
    payload["Input"] = String(_currentInput);
    payload["DateTime"] = _clock->GetDateTimeString();
    payload["FreeHeap"] = String(esp_get_free_heap_size());
    payload["FreePSRAM"] = String(ESP.getFreePsram());
    payload["FreeSketchSpace"] = String(ESP.getFreeSketchSpace());
    payload["ChipCores"] = String(ESP.getChipCores());
    payload["CPUFreqpCores"] = String(ESP.getCpuFreqMHz());
    payload["ChipModel"] = String(ESP.getChipModel());
    payload["FlashSize"] = String(ESP.getFlashChipSize());
    payload["FlashMode"] = "";
    payload["FrequencyDisplay"] = _frequencyDisplayText;
    payload["ClockDisplay1"] = _clockDisplayText0;
    payload["ClockDisplay2"] = _clockDisplayText1;
    payload["UpTime"] =  uptime_formatter::getUptime();
    payload["LoopTime"] =  String(LoopTime);
    payload["PowerSaveMode"] = String(_powersavemode);
    payload["FanRunning"] = String(pwmFan1.FanState);

    Mqtt::Publish(payload, "Radio", true);

    JsonDocument payload2;
    payload2["Preset"] = String(_currentPreset + 1);
    Mqtt::Publish(payload2, "Radio", true, SELECT);
}

void Radio::EnterPowerSaveMode(int lvl)
{
    if(lvl < 0)
        lvl = 0;
    if(lvl > 2)
        lvl = 2;

    pmLogging.LogLn("Entering powersaving mode " + String(lvl));

    _powersavemode = lvl;

    switch(lvl)
    {
        case 0:  // No power saving
            _freq_display->TurnOnOff(true);
            ClockDisplay.TurnOnOff(true);
            break;
        case 1: // minimal power saving
            _freq_display->TurnOnOff(true);
            ClockDisplay.TurnOnOff(false);
            break;
        default: // maximal power saving: both displays off, sound stays on
            _freq_display->TurnOnOff(false);
            ClockDisplay.TurnOnOff(false);
            break;
    }

    updatePresetLed();
}

// Collects input from the serial console and the front panel
Command Radio::readInputs()
{
    Command cmd = Command::None;

    if (Serial.available())
        cmd = CommandFromChar((char)Serial.read());

    int cha_btn = _channelButtons->Loop();
    if(cha_btn != 0)
    {
        pmLogging.LogLn("Channel button pressed: " + String(cha_btn));
        switch(cha_btn)
        {
            case 1: cmd = Command::InputLW; break;
            case 2: cmd = Command::InputMW; break;
            case 3: cmd = Command::InputSW1; break;
            case 4: cmd = Command::InputSW2; break;
            case 5: cmd = Command::InputSW3; break;
            case 6: cmd = Command::InputFM; break;
            case 7: cmd = Command::InputAux; break;       // phono
            case 8: cmd = Command::InputInternet; break;  // tape1
        }
    }

    int pre_btn = _preselectButtons->Loop();
    if(pre_btn != 0)
    {
        pmLogging.LogLn("Preselect button pressed: " + String(pre_btn));
        cmd = PresetCommand((uint8_t)(pre_btn - 1));
    }

    Command tunercmd = TunerButtons.Loop();
    if(tunercmd != Command::None)
        cmd = tunercmd;

    // The clock buttons have no function yet
    _clockButtons->Loop();

    return cmd;
}

// Things that only need to happen once per second
void Radio::secondTick(unsigned long now)
{
    TemperatureSensor1.Loop();
    PowerSensor.Loop();

    if(!TemperatureSensor1.IsActive())
    {
        // Without a temperature reading the fan runs, to be on the safe side
        if(!_fanFailsafe)
        {
            pmLogging.LogLn("No temperature sensor: fan stays on");
            pwmFan1.StartFan();
            _fanFailsafe = true;
        }
    }
    else
    {
        float temperature = TemperatureSensor1.GetLastTemperatureReading();

        if(temperature > Config::FAN_ON_TEMPERATURE && !pwmFan1.FanState)
            pwmFan1.StartFan();

        if(temperature < Config::FAN_OFF_TEMPERATURE && pwmFan1.FanState)
            pwmFan1.StopFan();
    }

    _clockDisplayText1 = _clock->GetDateTimeString(false);
    ClockDisplay.DisplayText(_clockDisplayText1, 1);

    _mqtt.Ensure(setupMQTT);

    if(_mqtt.Ready() && (now - _lastMQTTUpdate > 5000UL))
    {
        sendMQTTState();
        _lastMQTTUpdate = now;
    }
}

void Radio::Loop()
{
    // Work handed over by the other tasks
    UiQueue.Drain();

    // Draws "DEBUG" once, then has nothing to do
    if(_debugMode && _freq_display != nullptr)
        _freq_display->Loop();

    if(!setupdone || OTAOnly)
    {
        delay(20);
        return;
    }

    // A firmware update is being received: stop everything else
    if(pmCommonLib.OTAHandler.OTAOnly)
    {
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
        if(millis() - _otaStartedAt > 10UL * 60UL * 1000UL)
            ESP.restart();

        delay(20);
        return;
    }

#ifdef PMCOMMONLIB_HAS_DEBUG
    // The debug page reads devices from here, the task the buses belong to.
    // It does nothing as long as nobody has the page open.
    pmCommonLib.Debug.Loop();
#endif

    RotaryEncoder.Loop();

    Command cmd = readInputs();
    if(cmd != Command::None)
        ExecuteCommand(cmd);

    if(_player != nullptr)
        _player->Loop();

    // A band scan has ended: back to what was playing before, unless somebody
    // ended it by operating the radio
    if(_scanActive && !_fmtuner->Scanning())
    {
        _scanActive = false;
        if(_fmtuner->LastScanEnd() != FMTuner4735::ScanEnd::Interrupted && _scanReturnInput != _currentInput)
            SwitchInput(_scanReturnInput);
    }

    // Without internet time the clock is set by the time signal of an FM station
    time_t rdsTime;
    if(_player == _fmtuner && _fmtuner->TakeRdsTime(rdsTime) && !Clock::SystemTimeValid())
    {
        struct timeval tv = {rdsTime, 0};
        settimeofday(&tv, nullptr);

        pmLogging.LogLn("Clock set by RDS");
        if(_clock != nullptr)
            _clock->SetFromSystemTime();
    }

    unsigned long now = millis();
    if(now - _lastDisplayUpdate > 100)
    {
        _lastDisplayUpdate = now;

        if(_player != nullptr)
        {
            _clockDisplayText0 = _player->GetClockDisplayText();
            _frequencyDisplayText = _player->GetFreqDisplayText();

            ClockDisplay.DisplayText(_clockDisplayText0, 0);
            _freq_display->DisplayText(_frequencyDisplayText, _player->FreqDisplayFont());
        }
    }

    _freq_display->Loop();
    ClockDisplay.Loop();

    if(now - _lastClockUpdate > 1000)
    {
        _lastClockUpdate = now;
        secondTick(now);
    }

    // Only while a browser is watching
    if(WebUi::Wanted() && now - _lastWebState > 250)
    {
        _lastWebState = now;
        WebUi::Publish(buildWebState());
    }

    uint32_t stationsVersion = _inetRadio->PresetsVersion() + _fmtuner->PresetsVersion();
    if(!_stationsPublished || stationsVersion != _stationsVersion)
    {
        _stationsPublished = true;
        _stationsVersion = stationsVersion;
        publishStations();
    }

    // Let lower priority tasks run
    delay(1);
}

void Radio::HandleWebAction(const String &action, const String &value)
{
    pmLogging.LogLn("Web: " + action + " " + value);

    if(OTAOnly || !setupdone)
        return;

    if(action == "theme")
    {
        if(!WebUi::SetTheme(value))
            pmLogging.LogLn("Unknown design: " + value);
    }
    else if(action == "country")
    {
        _inetRadio->SetSeekCountry(value);
    }
    else if(action == "category")
    {
        _inetRadio->SetSeekCategory(value);
    }
    else if(action == "station")
    {
        if(_player == _inetRadio)
            _inetRadio->SetStation(value);
    }
    else if(action == "tune")
    {
        long frequency = value.toInt();
        if(_player == _fmtuner && frequency > 0 && frequency <= 65535)
            _fmtuner->TuneTo((uint16_t)frequency);
    }
}

// The preset lists for the stations page. They only change when somebody
// saves a station, so this is published on change instead of on a timer.
void Radio::publishStations()
{
    JsonDocument doc;

    _inetRadio->StationsJson(doc["inet"].to<JsonArray>());
    _fmtuner->StationsJson(doc["bands"].to<JsonArray>());
    _fmtuner->ScanJson(doc["scan"].to<JsonObject>());

    String json;
    serializeJson(doc, json);
    WebUi::PublishStations(std::move(json));
}

// list: "inet" or the name of a tuner band. json: an array with one entry per
// preset button, {"name":..,"url":..} for internet radio, a frequency for the
// tuner. The list is taken over completely or not at all.
void Radio::SaveStations(const String &list, const String &json)
{
    if(OTAOnly || !setupdone)
        return;

    JsonDocument doc;
    bool ok = !deserializeJson(doc, json) && doc.is<JsonArray>() && doc.as<JsonArray>().size() == Config::PRESET_COUNT;

    if(ok && list == "inet")
    {
        InternetRadio::Station stations[Config::PRESET_COUNT];
        for(uint8_t i = 0; i < Config::PRESET_COUNT; i++)
        {
            stations[i].name = doc[i]["name"] | "";
            stations[i].url = doc[i]["url"] | "";
        }

        ok = _inetRadio->SetPresets(stations);
    }
    else if(ok)
    {
        uint16_t frequencies[Config::PRESET_COUNT];
        for(uint8_t i = 0; i < Config::PRESET_COUNT && ok; i++)
        {
            // Anything but a whole number in range is refused, not rounded
            ok = doc[i].is<uint16_t>();
            frequencies[i] = ok ? doc[i].as<uint16_t>() : 0;
        }

        ok = ok && _fmtuner->SetBandPresets(list, frequencies);
    }

    pmLogging.LogLn(String(ok ? "Stations saved: " : "Stations rejected: ") + list);

    if(ok && _player != nullptr)
    {
        _currentPreset = _player->CurrentPreset();
        updatePresetLed();
    }
}

// Plays a station of the stations page without storing it. value is the
// stream address (list "inet") or the frequency in the unit of the band.
void Radio::PlayStation(const String &list, const String &name, const String &value)
{
    if(OTAOnly || !setupdone)
        return;

    pmLogging.LogLn("Web: play " + list + " " + value);

    if(list == "inet")
    {
        if(!InternetRadio::ValidStation({name, value}))
            return;

        ExecuteCommand(Command::InputInternet);
        if(_player == _inetRadio)
            _inetRadio->PlayUrl(name, value);
        return;
    }

    int band = _fmtuner->BandIndex(list);
    long frequency = value.toInt();
    if(band < 0 || frequency <= 0 || frequency > 65535)
        return;

    // The input buttons LW .. FM are the bands 0 .. 5
    ExecuteCommand(static_cast<Command>('a' + band));
    if(_player == _fmtuner)
        _fmtuner->TuneTo((uint16_t)frequency);
}

void Radio::ScanBand(const String &list)
{
    if(OTAOnly || !setupdone)
        return;

    pmLogging.LogLn("Web: scan " + list);

    if(list.length() == 0)
    {
        // Loop() switches back to what was playing
        _fmtuner->CancelScan();
        return;
    }

    int band = _fmtuner->BandIndex(list);
    if(band < 0 || _fmtuner->Scanning())
        return;

    uint8_t before = _currentInput;

    // The input buttons LW .. FM are the bands 0 .. 5
    ExecuteCommand(static_cast<Command>('a' + band));

    if(_player == _fmtuner && _fmtuner->StartScan())
    {
        _scanActive = true;
        _scanReturnInput = before;
    }
    else if(_currentInput != before)
    {
        SwitchInput(before);
    }
}

String Radio::buildWebState()
{
    JsonDocument doc;

    doc["device"] = Config::DEVICE_NAME;
    doc["model"] = Config::MODEL;
    doc["theme"] = WebUi::Theme();
    doc["input"] = _currentInput;
    doc["preset"] = _currentPreset + 1;
    doc["hasPresets"] = _player != nullptr && _player->HasPresets();
    doc["freq"] = _frequencyDisplayText;
    doc["line1"] = _clockDisplayText0;
    doc["line2"] = _clockDisplayText1;
    doc["time"] = _clock->GetDateTimeString();
    doc["uptime"] = uptime_formatter::getUptime();
    doc["loop"] = LoopTime;
    doc["psave"] = _powersavemode;
    doc["fan"] = (bool)pwmFan1.FanState;
    doc["spk"] = _spk->IsOn();

    JsonObject sys = doc["sys"].to<JsonObject>();
    sys["heap"] = esp_get_free_heap_size();
    sys["psram"] = ESP.getFreePsram();
    sys["sketch"] = ESP.getFreeSketchSpace();
    sys["chip"] = ESP.getChipModel();
    sys["cores"] = ESP.getChipCores();
    sys["mhz"] = ESP.getCpuFreqMHz();
    sys["flash"] = ESP.getFlashChipSize();
    // Why the device started: 1 power on, 3 software restart, 4 crash,
    // 5/6/7 watchdog, 9 brownout (esp_reset_reason_t)
    sys["reset"] = (int)esp_reset_reason();

    JsonObject net = doc["net"].to<JsonObject>();
    net["ssid"] = WiFi.SSID();
    net["rssi"] = WiFi.RSSI();
    net["ip"] = WiFi.localIP().toString();
    net["mqtt"] = Mqtt::Active();

    TemperatureSensor1.WebState(doc["env"].to<JsonObject>());
    PowerSensor.WebState(doc["pwr"].to<JsonObject>());

    JsonObject player = doc["player"].to<JsonObject>();
    if(_player != nullptr)
        _player->WebState(player);
    else
        player["type"] = "none";

    String json;
    serializeJson(doc, json);
    return json;
}

void Radio::SwitchInput(uint8_t newinput)
{
    if(newinput == _currentInput)
        return;

    Player *newPlayer = nullptr;
    uint8_t new_output = _currentOutput;

    switch(newinput)
    {
        case INPUT_FM:
        case INPUT_MW:
        case INPUT_SW1:
        case INPUT_SW2:
        case INPUT_SW3:
        case INPUT_LW:
            newPlayer = _fmtuner;
            new_output = OUTPUT_SI47XX;
            break;
        case INPUT_AUX:
            newPlayer = &AuxPlayer;
            new_output = OUTPUT_AUX;
            break;
        case INPUT_INET:
            newPlayer = _inetRadio;
            new_output = OUTPUT_VS1053;
            break;
        default:
            pmLogging.LogLn("Unknown input " + String(newinput));
            return;
    }

    pmLogging.LogLn("Switch Input to  " + String(newinput));

    // The wire antenna is for shortwave only, the ferrite rod serves LW and MW.
    // Switched before the band, so the chip tunes with the right antenna.
    _channel->SetAntenna(newinput >= INPUT_SW1 && newinput <= INPUT_SW3);

    // The input buttons LW .. FM select the band of the tuner
    if(newPlayer == _fmtuner)
        _fmtuner->SelectBand(newinput - 1);

    if(newPlayer != _player)
    {
        if(_player != nullptr)
        {
            pmLogging.LogLn("Stopping old player");
            _player->Stop();
        }

        pmLogging.LogLn("Starting new player");
        _player = newPlayer;
        _player->Start();
    }

    _currentPreset = _player->CurrentPreset();
    updatePresetLed();

    if(new_output != _currentOutput)
    {
        _spk->TurnOff();
        _channel->SetChannel(new_output);
        _currentOutput = new_output;
        _spk->TurnOn();
    }

    _currentInput = newinput;

    pmLogging.LogLn("Input switch done!");
}

Radio _radio;
