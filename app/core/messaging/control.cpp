#include "core/messaging/control.hpp"

#include <algorithm>
#include <cstring>
#include <optional>
#include <string_view>

namespace
{
constexpr double interval_max_s = 3600;

/* Only plain characters, because the id is sent back inside JSON. */
bool is_id(std::string_view text)
{
    constexpr const char *allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    return !text.empty() && (text.size() < sizeof Control::Result::id) &&
           (text.find_first_not_of(allowed) == std::string_view::npos);
}

bool set_interval(uint32_t &interval_s, const cJSON *value)
{
    const double seconds = cJSON_IsNumber(value) ? value->valuedouble : 0;

    if ((seconds < 1) || (seconds > interval_max_s) || (seconds != static_cast<uint32_t>(seconds)))
    {
        return false;
    }
    interval_s = static_cast<uint32_t>(seconds);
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
}
