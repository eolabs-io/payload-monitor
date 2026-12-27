#include "core/messaging/upload.hpp"

#include <algorithm>
#include <memory>

static unsigned long as_long(uint32_t value)
{
    return value; /* what %lu prints, on the board and on a Mac */
}

void Upload::append_sample(uint32_t sequence, const UtcClock &clock)
{
    const Sample &sample = queue_.at(sequence);
    const int64_t utc_ms  = sample.utc ? sample.utc->ms : clock.utc(sample.uptime_ms);

    /* The time is in two parts because the board's C library cannot print
     * 64-bit numbers. */
    json_.append("%s{\"id\":\"%s-%s-%lu\",\"utc_ms\":%lu%03lu", (count_ > 0) ? "," : "", id_.device, id_.boot,
                 as_long(sequence), static_cast<unsigned long>(utc_ms / 1000),
                 static_cast<unsigned long>(utc_ms % 1000));
    for (const Sample::Column &column : Sample::columns)
    {
        const auto value = column.value(sample);

        json_.append(",\"%s\":%s", column.name,
                     value ? format_decimal(*value, column.places, column.places).c_str() : "null");
    }
    json_.append("}");
}

void Upload::append_or_null(const char *name, std::optional<uint32_t> value)
{
    if (value)
    {
        json_.append(",\"%s\":%lu", name, as_long(*value));
    }
    else
    {
        json_.append(",\"%s\":null", name);
    }
}

void Upload::append_firmware(const FirmwareStatus &firmware)
{
    const char *quote = (firmware.problem != nullptr) ? "\"" : "";

    json_.append(",\"firmware\":{\"version\":\"%s\",\"on_trial\":%s,\"problem\":%s%s%s}", firmware.running.text().c_str(),
                 firmware.on_trial ? "true" : "false", quote, (firmware.problem != nullptr) ? firmware.problem : "null",
                 quote);
}

void Upload::append_status(const SystemStatus &status)
{
    const Settings &settings = control_.settings();
    const Health &health     = status.health;

    json_.append(",\"status\":{\"state\":\"%s\",\"problems\":[%s],\"network\":\"%s\",\"uptime_s\":%lu",
                 status.state(), status.problem_names("\"", ",").c_str(), status.network_name(),
                 as_long(status.uptime_s));
    append_or_null("clock_age_s", status.clock_age_s);
    json_.append(",\"waiting\":%lu,\"lost\":%lu,\"sample_interval_s\":%lu,\"send_interval_s\":%lu",
                 as_long(queue_.count()), as_long(queue_.lost()), as_long(settings.sample_interval_s),
                 as_long(settings.send_interval_s));
    json_.append(",\"reset_causes\":%lu,\"chip_degC\":%s,\"memory_free_min_bytes\":%lu", as_long(health.reset_causes),
                 health.chip_millicelsius ? format_decimal(*health.chip_millicelsius, 3, 3).c_str() : "null",
                 as_long(health.memory_free_min_bytes));
    append_or_null("stack_free_min_bytes",
                   health.tightest_stack ? std::optional(health.tightest_stack->free_min_bytes) : std::nullopt);
    json_.append("}");
}

/* The ids of unreported commands that were, or were not, rejected. */
void Upload::append_results(const char *name, bool rejected)
{
    const char *separator = "";

    json_.append(",\"%s\":[", name);
    for (size_t age = 0; age < Control::remembered; age++)
    {
        const Control::Result &result = control_.result(age);

        if ((result.id[0] != '\0') && !result.reported && (result.rejected == rejected))
        {
            json_.append("%s\"%s\"", separator, result.id);
            separator = ",";
        }
    }
    json_.append("]");
}

void Upload::build(const UtcClock &clock, const SystemStatus &status, const FirmwareStatus &firmware)
{
    const uint32_t wanted = std::min(queue_.count(), batch_max);

    json_.clear();
    json_.append("{\"device\":\"%s\",\"boot\":\"%s\"", id_.device, id_.boot);
    append_firmware(firmware);
    append_status(status);
    json_.append(",\"samples\":[");
    next_sequence_ = queue_.oldest();
    for (count_ = 0; count_ < wanted; count_++)
    {
        append_sample(next_sequence_, clock);
        next_sequence_++;
    }
    json_.append("]");
    append_results("done", false);
    append_results("rejected", true);
    json_.append("}");
}

bool Upload::accept(std::string_view reply)
{
    const std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_ParseWithLength(reply.data(), reply.size()),
                                                               cJSON_Delete);
    const cJSON *saved = cJSON_GetObjectItemCaseSensitive(json.get(), "saved");

    if (!cJSON_IsNumber(saved) || (saved->valuedouble != count_))
    {
        return false;
    }
    queue_.discard_before(next_sequence_);
    control_.results_delivered();
    control_.handle(cJSON_GetObjectItemCaseSensitive(json.get(), "commands"));
    return true;
}
