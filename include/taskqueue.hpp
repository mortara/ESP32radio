// Passing work between tasks.
//
// The firmware runs three tasks:
//   - the Arduino loop task ("UI"): buttons, displays, tuner, all I2C devices
//   - the network task: WiFi, MQTT, OTA, web server, HTTP downloads
//   - the audio task: reads the internet radio stream and feeds the VS1053
//
// Objects are owned by exactly one task. To make another task do something,
// post a function to its queue instead of calling into its objects directly.

#ifndef TASKQUEUE_H
#define TASKQUEUE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <atomic>
#include <functional>
#include "pmCommonLib.hpp"

class TaskQueue
{
    private:
        QueueHandle_t _queue = nullptr;

    public:
        void Begin(size_t length);

        // Hands fn to the task that drains this queue. Never blocks.
        // Returns false (and drops fn) if the queue is full or not started.
        bool Post(std::function<void()> fn);

        // Runs up to maxItems queued functions in the calling task.
        void Drain(int maxItems = 8);
};

// Drained by the Arduino loop task
extern TaskQueue UiQueue;
// Drained by the network task
extern TaskQueue NetQueue;

namespace Mqtt
{
    // Publishes a state message. Can be called from any task; the message is
    // dropped if MQTT is not connected or the outgoing queue is congested.
    void Publish(const JsonDocument &doc, const char *component, bool retain = false, MQTTClassType type = SENSOR);

    // Changes whenever the connection to the broker was (re)established.
    // 0 = never connected. Entities have to be announced again after a change.
    uint32_t Generation();

    bool Active();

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
