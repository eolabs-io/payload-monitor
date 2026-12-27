#include "core/messaging/control.hpp"

#include <algorithm>
#include <cstring>
#include <optional>
#include <string_view>

namespace
{
constexpr double interval_max_s = 3600;
/* Far more than there is room for, which the Updater checks. */
constexpr double firmware_max_bytes = 1e9;

/* Only plain characters, because the id is sent back inside JSON. */
bool is_id(std::string_view text)
{
    constexpr const char *allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    return !text.empty() && (text.size() < sizeof Control::Result::id) &&
           (text.find_first_not_of(allowed) == std::string_view::npos);
}

/* Nothing unless it is a whole number from 1 to `max`. */
std::optional<uint32_t> whole_number(const cJSON *value, double max)
{
    const double number = cJSON_IsNumber(value) ? value->valuedouble : 0;

    if ((number < 1) || (number > max) || (number != static_cast<uint32_t>(number)))
    {
        return std::nullopt;
    }
    return static_cast<uint32_t>(number);
}

bool set_interval(uint32_t &interval_s, const cJSON *value)
{
    const auto seconds = whole_number(value, interval_max_s);

    interval_s = seconds.value_or(interval_s);
    return seconds.has_value();
}

bool ask_for_update(std::optional<FirmwareRelease> &update, const cJSON *release)
{
    const char *name   = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(release, "version"));
    const auto version = Version::parse((name != nullptr) ? name : "");
    const auto size    = whole_number(cJSON_GetObjectItemCaseSensitive(release, "size"), firmware_max_bytes);

    if (!version || !size)
    {
        return false;
    }
    update = FirmwareRelease{*version, *size};
    return true;
}

bool do_action(Settings &settings, const cJSON *action)
{
    const std::string_view name = action->string;

    if (name == "set_sample_interval_s")
    {
        return set_interval(settings.sample_interval_s, action);
    }
    if (name == "set_send_interval_s")
    {
        return set_interval(settings.send_interval_s, action);
    }
    if (name == "sample_now")
    {
        settings.sample_now = true;
        return cJSON_IsTrue(action);
    }
    if (name == "update_firmware")
    {
        return ask_for_update(settings.update, action);
    }
    return false;
}

/* The settings after a command, or nothing if there is a mistake anywhere in it.
 * Everything in a command except its id is an action. */
std::optional<Settings> carry_out(Settings settings, const cJSON *command)
{
    unsigned actions = 0;

    for (const cJSON *item = command->child; item != nullptr; item = item->next)
    {
        if (std::string_view(item->string) != "id")
        {
            if (!do_action(settings, item))
            {
                return std::nullopt;
            }
            actions++;
        }
    }
    return (actions > 0) ? std::optional(settings) : std::nullopt;
}
} // namespace

Control::Result *Control::find_result(const char *id)
{
    const auto found = std::ranges::find_if(results_, [&](const Result &r) { return strcmp(r.id, id) == 0; });

    return (found != results_.end()) ? &*found : nullptr;
}

void Control::handle_one(const cJSON *command)
{
    const char *id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(command, "id"));

    if ((id == nullptr) || !is_id(id))
    {
        return;
    }
    Result *result = find_result(id);
    if (result == nullptr)
    {
        const auto changed = carry_out(settings_, command);

        settings_    = changed.value_or(settings_);
        result       = &results_[next_result_];
        next_result_ = (next_result_ + 1) % remembered;
        *result      = Result{.rejected = !changed};
        (void)strcpy(result->id, id); /* is_id has checked that it fits */
    }
    result->reported = false;
}

void Control::handle(const cJSON *commands)
{
    for (int i = 0; i < commands_per_reply; i++)
    {
        handle_one(cJSON_GetArrayItem(commands, i));
    }
}

void Control::results_delivered()
{
    for (Result &result : results_)
    {
        result.reported = true;
    }
    if (settings_.update)
    {
        update_ = std::exchange(settings_.update, std::nullopt);
    }
}
