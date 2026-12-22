// The radio in Home Assistant. The rest of the class is in radio.cpp.

#include "radio.hpp"
#include "pins.h"
#include "taskqueue.hpp"
#include "uptime_formatter.h"

namespace
{
    const unsigned long MqttIntervalMs = 5000UL;

    // All messages for the radio are short
    const unsigned int MaxMessageLength = 128;

    String topicOf(const char *type, const char *entity)
    {
        return String("homeassistant/") + type + "/" + Config::DEVICE_NAME + "_" + entity;
    }
}

// Called by the MQTT client inside the network task
void Radio::mqttCallback(char *topic, uint8_t *payload, unsigned int length)
{
    if(topic == nullptr || payload == nullptr || length == 0 || length > MaxMessageLength)
        return;

    String topicstr = String(topic);
    String msg;
    msg.reserve(length);
    for(unsigned int i = 0; i < length; i++)
        msg += (char)payload[i];

    UiQueue.Post([topicstr, msg]() { _radio.handleMqttMessage(topicstr, msg); });
}

void Radio::handleMqttMessage(const String &topic, const String &msg)
{
    pmLogging.LogLn(topic + ": " + msg);

    if(!operational())
        return;

    if(topic == topicOf("select", "Radio/Preset"))
    {
        Command cmd = CommandFromChar(msg[0]);
        if(msg.length() == 1 && IsPresetCommand(cmd))
            ExecuteCommand(cmd);
    }
    else if(topic == topicOf("select", "Internetradio/Country"))
    {
        _inetRadio->SetSeekCountry(msg);
    }
    else if(topic == topicOf("select", "Internetradio/Category"))
    {
        _inetRadio->SetSeekCategory(msg);
    }
    else if(topic == topicOf("select", "Internetradio/SeekStation"))
    {
        if(_player == _inetRadio)
            _inetRadio->SetStation(msg);
    }
    else if(_player == _fmtuner && msg == "PRESS")
    {
        if(topic == topicOf("button", "SI4735/StartSeek"))
            ExecuteCommand(Command::SeekUp);
        else if(topic == topicOf("button", "SI4735/StopSeek"))
            ExecuteCommand(Command::SeekStop);
    }
}

// Runs in the network task
bool Radio::setupMQTT()
{
    static const Mqtt::SensorInfo sensors[] = {
        {"Input", "", "", ""},
        {"DateTime", "", "", ""},
        {"FreeHeap", "", "", ""},
        {"FreePSRAM", "", "", ""},
        {"FreeSketchSpace", "", "", ""},
        {"ChipCores", "", "", ""},
        {"CPUFreqpCores", "", "", ""},
        {"ChipModel", "", "", ""},
        {"FlashSize", "", "", ""},
        {"FlashMode", "", "", ""},
        {"FrequencyDisplay", "", "", ""},
        {"ClockDisplay1", "", "", ""},
        {"ClockDisplay2", "", "", ""},
        {"UpTime", "", "", ""},
        {"LoopTime", "", "", ""},
        {"PowerSaveMode", "", "", ""},
        {"FanRunning", "", "", ""},
    };

    if(!Mqtt::AnnounceSensors("Radio", sensors))
        return false;

    pmCommonLib.MQTTConnector.SetupSelect("Preset", "Radio", "", "mdi:radio", {"1", "2", "3", "4", "5", "6", "7", "8"});
    return true;
}

void Radio::updateMqtt(unsigned long now)
{
    _mqtt.Ensure(setupMQTT);

    if(!_mqtt.Ready() || now - _lastMQTTUpdate <= MqttIntervalMs)
        return;

    _lastMQTTUpdate = now;
    sendMQTTState();
}

void Radio::sendMQTTState()
{
    JsonDocument state;
    state["Input"] = String((int)_currentInput.load());
    state["DateTime"] = _clock->GetDateTimeString();
    state["FreeHeap"] = String(esp_get_free_heap_size());
    state["FreePSRAM"] = String(ESP.getFreePsram());
    state["FreeSketchSpace"] = String(ESP.getFreeSketchSpace());
    state["ChipCores"] = String(ESP.getChipCores());
    state["CPUFreqpCores"] = String(ESP.getCpuFreqMHz());
    state["ChipModel"] = String(ESP.getChipModel());
    state["FlashSize"] = String(ESP.getFlashChipSize());
    state["FlashMode"] = "";
    state["FrequencyDisplay"] = _frequencyDisplayText;
    state["ClockDisplay1"] = _clockDisplayText0;
    state["ClockDisplay2"] = _clockDisplayText1;
    state["UpTime"] = uptime_formatter::getUptime();
    state["LoopTime"] = String(LoopTime);
    state["PowerSaveMode"] = String(_powerSaveLevel);
    state["FanRunning"] = String(_fan.IsRunning());
    Mqtt::Publish(state, "Radio", true);

    JsonDocument preset;
    preset["Preset"] = String(_currentPreset + 1);
    Mqtt::Publish(preset, "Radio", true, SELECT);
}
