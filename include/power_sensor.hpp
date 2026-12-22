#include <Arduino.h>
#include <Adafruit_INA219.h>
#include "pmCommonLib.hpp"
#include "mqtt_state.hpp"

#ifndef POWERSENSOR_H
#define POWERSENSOR_H

class PowerSensorClass : i2cdevice
{
    private:
        Adafruit_INA219 _ina;
        unsigned long _lastRead = 0;
        MqttEntities _mqtt;
        bool _active = false;
        float _current = 0;
        float _busvoltage = 0;
        float _shuntvoltage = 0;
        float _loadvoltage = 0;
        float _power = 0;
        static bool mqttSetup();

    public:
        void Begin(uint8_t adr);
        void Loop();
        void DisplayInfo();

        float GetLastCurrentReading();

        void WebState(JsonObject out)
        {
            out["ok"] = _active;
            out["current"] = _current;
            out["bus"] = _busvoltage;
            out["shunt"] = _shuntvoltage;
            out["load"] = _loadvoltage;
            out["power"] = _power;
        }
};

extern PowerSensorClass PowerSensor;

#endif
