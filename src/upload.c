#include "upload.h"

#include "format.h"

#define append(upload, ...) append_text((upload)->json, sizeof (upload)->json, __VA_ARGS__)

static void append_reading(upload_t *upload, const char *name, bool present, int32_t value, unsigned places)
{
    const decimal_text_t number = format_decimal(value, places, places);

    append(upload, ",\"%s\":%s", name, present ? number.text : "null");
}

static void append_sample(upload_t *upload, const device_id_t *id, uint32_t sequence, const sample_t *sample,
                          const utc_clock_t *clock)
{
    const int64_t utc_ms = sample->has_utc ? sample->utc_ms : utc_from_uptime(clock, sample->uptime_ms);

    /* The time is in two parts because the board's C library cannot print
     * 64-bit numbers. */
    append(upload, "%s{\"id\":\"%s-%s-%lu\",\"utc_ms\":%lu%03lu", (upload->count > 0U) ? "," : "", id->device,
           id->boot, (unsigned long)sequence, (unsigned long)(utc_ms / 1000), (unsigned long)(utc_ms % 1000));
#define APPEND_READING(name, present, value, places) \
    append_reading(upload, name, sample->present, sample->value, places);
    SAMPLE_READINGS(APPEND_READING)
    append(upload, "}");
}

/* A clock that was never set has no age. */
static void append_clock_age(upload_t *upload, const system_status_t *status)
{
    if (status->has_clock)
    {
        append(upload, ",\"clock_age_s\":%lu", (unsigned long)status->clock_age_s);
    }
    else
    {
        append(upload, ",\"clock_age_s\":null");
    }
}

static void append_status(upload_t *upload, const system_status_t *status, const sample_queue_t *queue,
                          const control_t *control)
{
    append(upload, ",\"status\":{\"state\":\"%s\",\"problems\":[%s],\"network\":\"%s\",\"uptime_s\":%lu",
           system_state_name(status), system_problems(status, "\"", ",").text, network_link_name(status->network),
           (unsigned long)status->uptime_s);
    append_clock_age(upload, status);
    append(upload, ",\"waiting\":%lu,\"lost\":%lu,\"sample_interval_s\":%lu,\"send_interval_s\":%lu}",
           (unsigned long)queue->count, (unsigned long)queue->lost, (unsigned long)control->sample_interval_s,
           (unsigned long)control->send_interval_s);
}

/* The ids of unreported commands that were, or were not, rejected. */
static void append_results(upload_t *upload, const char *name, const control_t *control, bool rejected)
{
    const char *separator = "";

    append(upload, ",\"%s\":[", name);
    for (uint32_t i = 0; i < COMMANDS_REMEMBERED; i++)
    {
        const command_result_t *result = &control->results[(control->next_result + i) % COMMANDS_REMEMBERED];

        if ((result->id[0] != '\0') && !result->reported && (result->rejected == rejected))
        {
            append(upload, "%s\"%s\"", separator, result->id);
            separator = ",";
        }
    }
    append(upload, "]");
}

bool upload_build(upload_t *upload, const device_id_t *id, const sample_queue_t *queue, const utc_clock_t *clock,
                  const control_t *control, const system_status_t *status)
{
    if (!clock->has_utc)
    {
        return false;
    }
    upload->json[0]       = '\0';
    upload->count         = 0;
    upload->next_sequence = queue->oldest;
    append(upload, "{\"device\":\"%s\",\"boot\":\"%s\"", id->device, id->boot);
    append_status(upload, status, queue, control);
    append(upload, ",\"samples\":[");
    while ((upload->count < queue->count) && (upload->count < UPLOAD_BATCH_MAX))
    {
        append_sample(upload, id, upload->next_sequence, sample_queue_get(queue, upload->next_sequence), clock);
        upload->count++;
        upload->next_sequence++;
    }
    append(upload, "]");
    append_results(upload, "done", control, false);
    append_results(upload, "rejected", control, true);
    append(upload, "}");
    return true;
}

bool upload_accept(const upload_t *upload, const char *reply, size_t size, sample_queue_t *queue, control_t *control)
{
    cJSON *json        = cJSON_ParseWithLength(reply, size);
    const cJSON *saved = cJSON_GetObjectItemCaseSensitive(json, "saved");
    const bool all     = cJSON_IsNumber(saved) && (saved->valuedouble == (double)upload->count);

    if (all)
    {
        sample_queue_discard_before(queue, upload->next_sequence);
        control_results_delivered(control);
        control_handle(control, cJSON_GetObjectItemCaseSensitive(json, "commands"));
    }
    cJSON_Delete(json);
    return all;
}
