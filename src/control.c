#include "control.h"

#include <string.h>

control_t control_start(void)
{
    return (control_t){
        .sample_interval_s = SAMPLE_INTERVAL_S,
        .send_interval_s   = SEND_INTERVAL_S,
    };
}

/* Only plain characters, because the id is sent back inside JSON. */
static bool is_id(const char *text)
{
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    const size_t length         = strlen(text);

    return (length > 0U) && (length < COMMAND_ID_SIZE) && (strspn(text, allowed) == length);
}

static bool set_interval(uint32_t *interval_s, const cJSON *value)
{
    const double seconds = cJSON_IsNumber(value) ? value->valuedouble : 0.0;

    if ((seconds < 1.0) || (seconds > INTERVAL_MAX_S) || (seconds != (double)(uint32_t)seconds))
    {
        return false;
    }
    *interval_s = (uint32_t)seconds;
    return true;
}

static bool do_action(control_t *control, const cJSON *action)
{
    if (strcmp(action->string, "set_sample_interval_s") == 0)
    {
        return set_interval(&control->sample_interval_s, action);
    }
    if (strcmp(action->string, "set_send_interval_s") == 0)
    {
        return set_interval(&control->send_interval_s, action);
    }
    if (strcmp(action->string, "sample_now") == 0)
    {
        control->sample_now = true;
        return cJSON_IsTrue(action);
    }
    return false;
}

/* Everything in a command except its id is an action. Works on a copy, so that
 * a command with a mistake in it changes nothing. */
static bool carry_out(control_t *control, const cJSON *command)
{
    control_t changed = *control;
    unsigned actions  = 0;

    for (const cJSON *item = command->child; item != NULL; item = item->next)
    {
        if (strcmp(item->string, "id") != 0)
        {
            if (!do_action(&changed, item))
            {
                return false;
            }
            actions++;
        }
    }
    if (actions == 0U)
    {
        return false;
    }
    *control = changed;
    return true;
}

static command_result_t *find_result(control_t *control, const char *id)
{
    for (uint32_t i = 0; i < COMMANDS_REMEMBERED; i++)
    {
        if (strcmp(control->results[i].id, id) == 0)
        {
            return &control->results[i];
        }
    }
    return NULL;
}

static void handle(control_t *control, const cJSON *command)
{
    const char *id = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(command, "id"));
    command_result_t *result;

    if ((id == NULL) || !is_id(id))
    {
        return;
    }
    result = find_result(control, id);
    if (result == NULL)
    {
        const bool done = carry_out(control, command);

        result  = &control->results[control->next_result];
        *result = (command_result_t){.rejected = !done};
        (void)strcpy(result->id, id);
        control->next_result = (control->next_result + 1U) % COMMANDS_REMEMBERED;
    }
    result->reported = false;
}

void control_handle(control_t *control, const cJSON *commands)
{
    for (int i = 0; i < COMMANDS_PER_REPLY; i++)
    {
        handle(control, cJSON_GetArrayItem(commands, i));
    }
}

void control_results_delivered(control_t *control)
{
    for (uint32_t i = 0; i < COMMANDS_REMEMBERED; i++)
    {
        control->results[i].reported = true;
    }
}
