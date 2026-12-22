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
#include <functional>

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

#endif
