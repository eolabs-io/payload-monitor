#ifndef MUTEX_HPP
#define MUTEX_HPP

#include "FreeRTOS.h"
#include "semphr.h"

/* Lets one task at a time use something. */
class Mutex
{
public:
    /* Call once, before any task uses it. False if there is not enough memory. */
    bool start()
    {
        handle_ = xSemaphoreCreateMutex();
        return handle_ != nullptr;
    }

    /* Holds the mutex while it exists. */
    class Lock
    {
    public:
        explicit Lock(const Mutex &mutex) : handle_(mutex.handle_) { (void)xSemaphoreTake(handle_, portMAX_DELAY); }
        ~Lock() { (void)xSemaphoreGive(handle_); }
        Lock(const Lock &)            = delete;
        Lock &operator=(const Lock &) = delete;

    private:
        SemaphoreHandle_t handle_;
    };

private:
    SemaphoreHandle_t handle_ = nullptr;
};

#endif
