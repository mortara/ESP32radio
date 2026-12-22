// The radio's values in Home Assistant: state messages and the announcement of
// the entities they belong to. The connection itself is the library's business
// and lives in the network task.

#ifndef MQTT_STATE_H
#define MQTT_STATE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <atomic>
#include <functional>
#include "pmCommonLib.hpp"

namespace Mqtt
{
    // Publishes a state message. Can be called from any task; the message is
    // dropped if MQTT is not connected or the outgoing queue is congested.
    void Publish(const JsonDocument &doc, const char *component, bool retain = false, MQTTClassType type = SENSOR);

    // Changes whenever the connection to the broker was (re)established.
    // 0 = never connected. Entities have to be announced again after a change.
    uint32_t Generation();

    bool Active();

    // One value of a component as Home Assistant shows it
    struct SensorInfo
    {
        const char *name;
        const char *deviceClass;
        const char *unit;
        const char *icon;
    };

    // Network task: announces the sensors of a component. False if that did
    // not work and has to be repeated.
    bool AnnounceSensors(const char *component, const SensorInfo *sensors, size_t count);

    template <size_t Count>
    bool AnnounceSensors(const char *component, const SensorInfo (&sensors)[Count])
    {
        return AnnounceSensors(component, sensors, Count);
    }

    // Called by the network task after pmCommonLib.Loop()
    void NetLoop();
}

// Keeps track of whether a component has announced its Home Assistant
// entities for the current MQTT connection. The setup function runs in the
// network task and returns true on success.
class MqttEntities
{
    private:
        std::atomic<uint32_t> _generation{0};
        std::atomic<bool> _pending{false};

    public:
        // Entities are announced for the current connection
        bool Ready() const;

        // Schedules setup if needed. Cheap, call it regularly.
        void Ensure(std::function<bool()> setup);
};

#endif
