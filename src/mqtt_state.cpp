#include "mqtt_state.hpp"
#include "taskqueue.hpp"
#include <list>
#include <memory>

namespace
{
    // State messages are dropped above this backlog in the library's queue
    const size_t MaxStateBacklog = 30;
    // The queue not running empty for this long means the connection is stuck
    const unsigned long StuckTimeoutMs = 30000UL;

    std::atomic<uint32_t> s_generation{0};
    std::atomic<bool> s_active{false};
    std::atomic<size_t> s_backlog{0};

    bool s_wasActive = false;
    unsigned long s_stuckSince = 0;

    void nextGeneration()
    {
        uint32_t next = s_generation.load() + 1;
        if(next == 0)
            next = 1;
        s_generation = next;
    }

    // Empties the library's queue and connects again. Everything has to be
    // announced again after that.
    void reconnectStuck()
    {
        pmLogging.LogLn("MQTT queue is stuck, reconnecting ...");

        std::list<MQTTMessages *> *tasks = pmCommonLib.MQTTConnector.Tasks;
        while(!tasks->empty())
        {
            delete tasks->front();
            tasks->pop_front();
        }
        s_backlog = 0;

        pmCommonLib.MQTTConnector.Connect();
        nextGeneration();
    }
}

namespace Mqtt
{
    uint32_t Generation()
    {
        return s_generation;
    }

    bool Active()
    {
        return s_active;
    }

    void Publish(const JsonDocument &doc, const char *component, bool retain, MQTTClassType type)
    {
        if(!s_active || s_backlog > MaxStateBacklog)
            return;

        // shared_ptr: std::function has to be copyable, the document is copied only once
        std::shared_ptr<JsonDocument> copy = std::make_shared<JsonDocument>(doc);
        String comp = component;

        NetQueue.Post([copy, comp, retain, type]() {
            if(pmCommonLib.MQTTConnector.isActive())
                pmCommonLib.MQTTConnector.PublishMessage(*copy, comp, retain, "", type);
        });
    }

    bool AnnounceSensors(const char *component, const SensorInfo *sensors, size_t count)
    {
        for(size_t i = 0; i < count; i++)
        {
            const SensorInfo &sensor = sensors[i];
            bool ok = pmCommonLib.MQTTConnector.SetupSensor(sensor.name, component, sensor.deviceClass, sensor.unit, sensor.icon);

            // Without a connection already the first one fails
            if(!ok && i == 0)
            {
                pmLogging.LogLn("Unable to set up the MQTT sensors of " + String(component));
                return false;
            }
        }

        pmLogging.LogLn("MQTT sensors of " + String(component) + " set up");
        return true;
    }

    void NetLoop()
    {
        if(!pmCommonLib.MQTTConnector.IsSetup())
            return;

        bool active = pmCommonLib.MQTTConnector.isActive();

        if(active && !s_wasActive)
            nextGeneration();

        s_wasActive = active;
        s_active = active;

        bool hasQueue = pmCommonLib.MQTTConnector.Tasks != nullptr;
        size_t backlog = hasQueue ? pmCommonLib.MQTTConnector.Tasks->size() : 0;
        s_backlog = backlog;

        // The library only notices a lost connection in some cases. Normally its
        // queue runs empty within seconds. If it never does for a long time,
        // force a reconnect and have everything announced again.
        unsigned long now = millis();
        bool stuck = active && backlog > 0 && now - s_stuckSince > StuckTimeoutMs;

        if(stuck)
            reconnectStuck();

        if(stuck || !active || backlog == 0)
            s_stuckSince = now;
    }
}

bool MqttEntities::Ready() const
{
    uint32_t generation = Mqtt::Generation();
    return generation != 0 && _generation == generation;
}

void MqttEntities::Ensure(std::function<bool()> setup)
{
    uint32_t generation = Mqtt::Generation();

    if(generation == 0 || _generation == generation || !Mqtt::Active())
        return;

    if(_pending.exchange(true))
        return;

    bool posted = NetQueue.Post([this, generation, setup]() {
        if(setup())
            _generation = generation;
        _pending = false;
    });

    if(!posted)
        _pending = false;
}
