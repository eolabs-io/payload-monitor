#ifndef RTOS_TASK_HPP
#define RTOS_TASK_HPP

#include "FreeRTOS.h"
#include "core/watching/watch.hpp"
#include "task.h"

/* Something that runs at the same time as the others. It must last as long as
 * the program, because the task keeps using it. */
class RtosTask
{
public:
    /* In 4-byte words. Publishing a sample takes about 1.7 KB. */
    static constexpr configSTACK_DEPTH_TYPE usual_stack = 1024;

    /* False if there is not enough memory. */
    bool start(const char *name, UBaseType_t priority, configSTACK_DEPTH_TYPE stack_words = usual_stack)
    {
        watched_.name = name;
        return xTaskCreate(enter, name, stack_words, this, priority, nullptr) == pdPASS;
    }

    /* For the Supervisor. */
    constexpr const Watched &watched() const { return watched_; }

protected:
    /* More than any step takes that has no promise of its own, even with every
     * sensor stuck. */
    static constexpr uint32_t usual_step_ms = 60000;

    constexpr RtosTask() = default;
    ~RtosTask()          = default;

    static uint32_t uptime_ms() { return xTaskGetTickCount() * portTICK_PERIOD_MS; }

    /* The chip restarts if this task does not promise, sleep or finish again by then. */
    void promise_within(uint32_t milliseconds) { watched_.promise.make(uptime_ms(), milliseconds); }

    /* Leaves time for a usual step afterwards. */
    void sleep_ms(uint32_t milliseconds)
    {
        promise_within(milliseconds + usual_step_ms);
        vTaskDelay(pdMS_TO_TICKS(milliseconds));
    }

    /* Stops this task for good. */
    void finish()
    {
        watched_.promise.release();
        vTaskSuspend(nullptr);
    }

    [[noreturn]] virtual void run() = 0;

private:
    static void enter(void *task) { static_cast<RtosTask *>(task)->run(); }

    Watched watched_;
};

#endif
