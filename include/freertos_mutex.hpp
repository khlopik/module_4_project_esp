#pragma once

#include "freertos/FreeRTOS.h"

namespace mutex
{
    class MutexGuard
    {
    public:
        explicit MutexGuard(SemaphoreHandle_t mutex, TickType_t ticksToWait = portMAX_DELAY)
            : mutex_(mutex), locked_(false)
        {
            if (mutex_ != nullptr)
            {
                locked_ = (xSemaphoreTake(mutex_, ticksToWait) == pdTRUE);
            }
        }

        ~MutexGuard()
        {
            if (locked_ && mutex_ != nullptr)
            {
                xSemaphoreGive(mutex_);
            }
        }

        MutexGuard(const MutexGuard &) = delete;
        MutexGuard &operator=(const MutexGuard &) = delete;

        bool isLocked() const { return locked_; }

    private:
        SemaphoreHandle_t mutex_;
        bool locked_;
    };
}