#include "taskqueue.hpp"
#include <memory>

void TaskQueue::Begin(size_t length)
{
    if(_queue == nullptr)
        _queue = xQueueCreate(length, sizeof(std::function<void()> *));
}

bool TaskQueue::Post(std::function<void()> fn)
{
    if(_queue == nullptr)
        return false;

    std::function<void()> *item = new std::function<void()>(std::move(fn));

    if(xQueueSend(_queue, &item, 0) != pdTRUE)
    {
        delete item;
        return false;
    }

    return true;
}

void TaskQueue::Drain(int maxItems)
{
    if(_queue == nullptr)
        return;

    std::function<void()> *item = nullptr;

    while(maxItems-- > 0 && xQueueReceive(_queue, &item, 0) == pdTRUE)
    {
        (*item)();
        delete item;
    }
}

TaskQueue UiQueue;
TaskQueue NetQueue;

namespace Mqtt
{
    // State messages are dropped above this backlog in the library's queue
    static const size_t MaxStateBacklog = 30;
    // The queue not running empty for this long means the connection is stuck
    static const unsigned long StuckTimeoutMs = 30000UL;

    static std::atomic<uint32_t> s_generation{0};
    static std::atomic<bool> s_active{false};
    static std::atomic<size_t> s_backlog{0};

    static bool s_wasActive = false;
    static unsigned long s_stuckSince = 0;

    static void nextGeneration()
    {
        uint32_t next = s_generation.load() + 1;
        if(next == 0)
            next = 1;
        s_generation = next;
    }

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

    void NetLoop()
    {
        if(!pmCommonLib.MQTTConnector.IsSetup())
            return;

        bool active = pmCommonLib.MQTTConnector.isActive();

        if(active && !s_wasActive)
            nextGeneration();

        s_wasActive = active;
        s_active = active;

        size_t backlog = 0;
        if(pmCommonLib.MQTTConnector.Tasks != nullptr)
            backlog = pmCommonLib.MQTTConnector.Tasks->size();
        s_backlog = backlog;

        // The library only notices a lost connection in some cases. Normally its
        // queue runs empty within seconds. If it never does for a long time,
        // force a reconnect and have everything announced again.
        unsigned long now = millis();
        if(!active || backlog == 0)
        {
            s_stuckSince = now;
        }
        else if(now - s_stuckSince > StuckTimeoutMs)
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

            s_stuckSince = now;
        }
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
