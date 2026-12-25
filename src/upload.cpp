#include "upload.h"

#include <algorithm>
#include <memory>

static unsigned long as_long(uint32_t value)
{
    return value; /* what %lu prints, on the board and on a Mac */
}

void Upload::append_sample(const DeviceId &id, uint32_t sequence, const Sample &sample, const UtcClock &clock)
{
    const int64_t utc_ms = sample.utc ? sample.utc->ms : clock.utc(sample.uptime_ms);

    /* The time is in two parts because the board's C library cannot print
     * 64-bit numbers. */
    json_.append("%s{\"id\":\"%s-%s-%lu\",\"utc_ms\":%lu%03lu", (count_ > 0) ? "," : "", id.device, id.boot,
                 as_long(sequence), static_cast<unsigned long>(utc_ms / 1000),
                 static_cast<unsigned long>(utc_ms % 1000));
    for (const Column &column : sample_columns)
    {
        const auto value = column.value(sample);

        json_.append(",\"%s\":%s", column.name,
                     value ? format_decimal(*value, column.places, column.places).c_str() : "null");
    }
    json_.append("}");
}

void Upload::append_status(const SystemStatus &status, const SampleQueue &queue, const Settings &settings)
{
    json_.append(",\"status\":{\"state\":\"%s\",\"problems\":[%s],\"network\":\"%s\",\"uptime_s\":%lu",
                 status.state(), status.problem_names("\"", ",").c_str(), network_link_name(status.network),
                 as_long(status.uptime_s));
    if (status.clock_age_s)
    {
        json_.append(",\"clock_age_s\":%lu", as_long(*status.clock_age_s));
    }
    else
    {
        json_.append(",\"clock_age_s\":null");
    }
    json_.append(",\"waiting\":%lu,\"lost\":%lu,\"sample_interval_s\":%lu,\"send_interval_s\":%lu}",
                 as_long(queue.count()), as_long(queue.lost()), as_long(settings.sample_interval_s),
                 as_long(settings.send_interval_s));
}

/* The ids of unreported commands that were, or were not, rejected. */
void Upload::append_results(const char *name, const Control &control, bool rejected)
{
    const char *separator = "";

    json_.append(",\"%s\":[", name);
    for (size_t age = 0; age < Control::remembered; age++)
    {
        const Control::Result &result = control.result(age);

        if ((result.id[0] != '\0') && !result.reported && (result.rejected == rejected))
        {
            json_.append("%s\"%s\"", separator, result.id);
            separator = ",";
        }
    }
    json_.append("]");
}

void Upload::build(const DeviceId &id, const SampleQueue &queue, const UtcClock &clock, const Control &control,
                   const SystemStatus &status)
{
    const uint32_t wanted = std::min(queue.count(), batch_max);

    json_.clear();
    json_.append("{\"device\":\"%s\",\"boot\":\"%s\"", id.device, id.boot);
    append_status(status, queue, control.settings);
    json_.append(",\"samples\":[");
    next_sequence_ = queue.oldest();
    for (count_ = 0; count_ < wanted; count_++)
    {
        append_sample(id, next_sequence_, queue.at(next_sequence_), clock);
        next_sequence_++;
    }
    json_.append("]");
    append_results("done", control, false);
    append_results("rejected", control, true);
    json_.append("}");
}

bool Upload::accept(std::string_view reply, SampleQueue &queue, Control &control) const
{
    const std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_ParseWithLength(reply.data(), reply.size()),
                                                               cJSON_Delete);
    const cJSON *saved = cJSON_GetObjectItemCaseSensitive(json.get(), "saved");

    if (!cJSON_IsNumber(saved) || (saved->valuedouble != count_))
    {
        return false;
    }
    queue.discard_before(next_sequence_);
    control.results_delivered();
    control.handle(cJSON_GetObjectItemCaseSensitive(json.get(), "commands"));
    return true;
}
