#include "temperature_sensor.hpp"

void TemperatureSensorClass::Begin(uint8_t adr)
{
    i2cdevice::Setup(&Wire, adr);

    if(!isActive())
    {
        pmLogging.LogLn("temperature sensor not found!");
        return;
    }

    pmLogging.LogLn("Initializing temperature sensor");

    if(_bmp.begin())
        _active = true;

    _lastRead = millis();
}

bool TemperatureSensorClass::mqttSetup()
{
    static const Mqtt::SensorInfo sensors[] = {
        {"Temperature", "temperature", "°C", "mdi:temperature-celsius"},
        {"Pressure", "pressure", "Pa", "mdi:air-filter"},
        {"Altitude", "", "m", ""},
    };

    return Mqtt::AnnounceSensors("BMP180", sensors);
}

void TemperatureSensorClass::DisplayInfo()
{
    pmLogging.LogLn("Temperature = " + String(_temperature) + " *C");
    pmLogging.LogLn("Pressure = " + String(_pressure) + " Pa");
    pmLogging.LogLn("Altitude = " + String(_altitude) + " m");
}

float TemperatureSensorClass::GetLastTemperatureReading()
{
    return _temperature;
}

void TemperatureSensorClass::Loop()
{
    if(!_active)
        return;

    unsigned long now = millis();
    if(!_firstRead && now - _lastRead < 15000UL)
        return;

    _firstRead = false;
    _lastRead = now;

    _mqtt.Ensure(mqttSetup);

    _temperature = _bmp.readTemperature();
    _pressure = _bmp.readPressure();
    _altitude = _bmp.readAltitude();

    if(_mqtt.Ready())
    {
        JsonDocument payload;
        payload["Temperature"] = String(_temperature);
        payload["Pressure"] = String(_pressure);
        payload["Altitude"] = String(_altitude);

        Mqtt::Publish(payload, "BMP180");
    }
}

TemperatureSensorClass TemperatureSensor1;
