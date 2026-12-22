#include "power_sensor.hpp"

void PowerSensorClass::Begin(uint8_t adr)
{
    i2cdevice::Setup(&Wire, adr);

    pmLogging.LogLn("Initializing power sensor");
    if(!isActive())
    {
        pmLogging.LogLn("Power sensor not found!");
        return;
    }

    if(_ina.begin())
    {
        _ina.setCalibration_16V_400mA();
        _active = true;
    }

    _lastRead = millis();
}

bool PowerSensorClass::mqttSetup()
{
    static const Mqtt::SensorInfo sensors[] = {
        {"Current", "current", "mA", "mdi:current-dc"},
        {"BusVoltage", "voltage", "V", "mdi:flash-triangle"},
        {"ShuntVoltage", "voltage", "mV", "mdi:flash-triangle"},
        {"LoadVoltage", "voltage", "V", "mdi:flash-triangle"},
        {"Power", "power", "W", "mdi:flash-triangle"},
    };

    return Mqtt::AnnounceSensors("INA219", sensors);
}

void PowerSensorClass::DisplayInfo()
{
    pmLogging.LogLn("Current = " + String(_current) + " mA");
    pmLogging.LogLn("BusVoltage = " + String(_busvoltage) + " V");
    pmLogging.LogLn("ShuntVoltage = " + String(_shuntvoltage) + " mV");
    pmLogging.LogLn("Power = " + String(_power) + " W");
}

float PowerSensorClass::GetLastCurrentReading()
{
    return _current;
}

void PowerSensorClass::Loop()
{
    if(!_active)
        return;

    unsigned long now = millis();
    if(now - _lastRead < 10000UL)
        return;

    _lastRead = now;

    _mqtt.Ensure(mqttSetup);

    _current = _ina.getCurrent_mA();
    _busvoltage = _ina.getBusVoltage_V();
    _shuntvoltage = _ina.getShuntVoltage_mV();
    _loadvoltage = _busvoltage + (_shuntvoltage / 1000.0);
    _power = _ina.getPower_mW() / 1000.0;

    if(_mqtt.Ready())
    {
        JsonDocument payload;
        payload["Current"] = String(_current);
        payload["BusVoltage"] = String(_busvoltage);
        payload["ShuntVoltage"] = String(_shuntvoltage);
        payload["LoadVoltage"] = String(_loadvoltage);
        payload["Power"] = String(_power);

        Mqtt::Publish(payload, "INA219");
    }
}

PowerSensorClass PowerSensor;
