#include "hal/board_health.hpp"

#include <algorithm>
#include <span>

#include "fsl_ocotp.h"
#include "fsl_power.h"

/* Health's reset causes have the same bits as NXP's. */
static_assert((kPOWER_ResetCauseSysResetReq == 1) && (kPOWER_ResetCauseLockup == 2) && (kPOWER_ResetCauseWdt == 4) &&
              (kPOWER_ResetCauseApResetReq == 8) && (kPOWER_ResetCauseCodeWdt == 16) && (kPOWER_ResetCauseItrc == 32) &&
              (kPOWER_ResetCauseResetB == 64) && (kPOWER_ResetCauseAll == 127));

namespace
{
constexpr uint32_t qfn_package = 0;
/* What NXP's cau_temperature_enable sets, which otherwise only Wi-Fi calls. */
constexpr uint32_t trigger_mode = 2;

bool is_qfn()
{
    uint32_t package = 0;

    (void)OCOTP_OtpInit();
    const bool known = (OCOTP_ReadPackage(&package) == kStatus_Success);
    (void)OCOTP_OtpDeinit();
    return known && (package == qfn_package);
}

uint32_t raw_temperature()
{
    return (SENSOR_CTRL->TSEN_CTRL_1_REG_2 & SENSOR_CTRL_TSEN_CTRL_1_REG_2_TSEN_TEMP_VALUE_MASK) >>
           SENSOR_CTRL_TSEN_CTRL_1_REG_2_TSEN_TEMP_VALUE_SHIFT;
}
} // namespace

void BoardHealth::start()
{
    qfn_ = is_qfn();
    SENSOR_CTRL->TSEN_CTRL_1_REG_1 =
        (SENSOR_CTRL->TSEN_CTRL_1_REG_1 & ~SENSOR_CTRL_TSEN_CTRL_1_REG_1_TSEN_TRIGGER_MODE_MASK) |
        SENSOR_CTRL_TSEN_CTRL_1_REG_1_TSEN_TRIGGER_MODE(trigger_mode);
}

/* None if there are more tasks than there is room for. */
std::optional<StackSpace> BoardHealth::tightest_stack()
{
    std::optional<StackSpace> found;

    vTaskSuspendAll(); /* so that no task, and its name, can go away meanwhile */
    const auto tasks = std::span(tasks_).first(uxTaskGetSystemState(tasks_.data(), tasks_.size(), nullptr));
    const auto least = std::ranges::min_element(tasks, {}, &TaskStatus_t::usStackHighWaterMark);

    if (least != tasks.end())
    {
        found.emplace();
        found->task.append("%s", least->pcTaskName);
        found->free_min_bytes = least->usStackHighWaterMark * sizeof(StackType_t);
    }
    (void)xTaskResumeAll();
    return found;
}

Health BoardHealth::read()
{
    return {
        .reset_causes          = POWER_GetResetCause(),
        .memory_free_min_bytes = xPortGetMinimumEverFreeHeapSize(),
        .chip_millicelsius     = chip_millicelsius(raw_temperature(), qfn_),
        .tightest_stack        = tightest_stack(),
    };
}
