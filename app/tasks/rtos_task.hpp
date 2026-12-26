#ifndef RTOS_TASK_HPP
#define RTOS_TASK_HPP

#include "FreeRTOS.h"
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
        return xTaskCreate(enter, name, stack_words, this, priority, nullptr) == pdPASS;
    }

protected:
    ~RtosTask() = default;

    [[noreturn]] virtual void run() = 0;

private:
    static void enter(void *task) { static_cast<RtosTask *>(task)->run(); }
};

#endif
