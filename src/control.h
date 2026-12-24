#ifndef CONTROL_H
#define CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#include "cJSON.h"

/* Commands from the server; docs/api.md describes them. */

#define COMMAND_ID_SIZE      37U /* room for a UUID */
#define COMMANDS_PER_REPLY   8
#define COMMANDS_REMEMBERED  16U
#define INTERVAL_MAX_S       3600U
#define SAMPLE_INTERVAL_S    1U /* at power-up */
#define SEND_INTERVAL_S      10U

typedef struct
{
    char id[COMMAND_ID_SIZE]; /* empty if this place is unused */
    bool rejected;
    bool reported; /* the server knows the outcome */
} command_result_t;

typedef struct
{
    uint32_t sample_interval_s;
    uint32_t send_interval_s;
    bool sample_now; /* whoever takes the reading clears this */
    uint32_t next_result;
    command_result_t results[COMMANDS_REMEMBERED];
} control_t;

/* The settings at power-up. */
control_t control_start(void);

/* Carry out the commands in a reply, at most COMMANDS_PER_REPLY of them; the
 * server sends the rest again. One seen before is only reported again. */
void control_handle(control_t *control, const cJSON *commands);

/* The server has received every result so far. */
void control_results_delivered(control_t *control);

#endif
