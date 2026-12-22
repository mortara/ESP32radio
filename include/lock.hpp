#include <Arduino.h>

#ifndef LOCK_H
#define LOCK_H

// Holds a mutex for the lifetime of the object, if it got it: check that with
// if(lock) when there is a time limit or the mutex may not exist yet.
class Lock
{
    private:
        SemaphoreHandle_t _mutex;
        bool _held;

    public:
        static const uint32_t Forever = UINT32_MAX;

        explicit Lock(SemaphoreHandle_t mutex, uint32_t timeoutMs = Forever)
            : _mutex(mutex)
        {
            TickType_t ticks = timeoutMs == Forever ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
            _held = _mutex != nullptr && xSemaphoreTake(_mutex, ticks) == pdTRUE;
        }

        ~Lock()
        {
            if(_held)
                xSemaphoreGive(_mutex);
        }

        Lock(const Lock &) = delete;
        Lock &operator=(const Lock &) = delete;

        explicit operator bool() const { return _held; }
};

#endif
