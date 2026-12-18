#include <Arduino.h>
#include <Adafruit_BMP085.h>
#include <WiFi.h>
#include "pmCommonLib.hpp"
#include "taskqueue.hpp"


#ifndef TEMPSENSOR_H
#define TEMPSENSOR_H
class TemperatureSensorClass : i2cdevice
{
    private:
        Adafruit_BMP085 _bmp;
        unsigned long _lastRead = 0;
        bool _firstRead = true;
        MqttEntities _mqtt;
        bool _active = false;
        float _temperature = 0;
        int32_t _pressure = 0;
        float _altitude = 0;
        static bool mqttSetup();

    public:
        void Begin(uint8_t adr);
        void Loop();
        void DisplayInfo();
        float GetLastTemperatureReading();

        // The sensor was found and delivers readings
        bool IsActive() { return _active; }

        void WebState(JsonObject out)
        {
            out["ok"] = _active;
            out["temp"] = _temperature;
            out["press"] = _pressure;
            out["alt"] = _altitude;
        }
        
};

extern TemperatureSensorClass TemperatureSensor1;

#endif