#include "taskqueue.hpp"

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
