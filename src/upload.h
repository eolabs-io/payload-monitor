#ifndef UPLOAD_H
#define UPLOAD_H

#include "control.h"
#include "ntp.h"
#include "sample_queue.h"
#include "system_status.h"

/* The messages exchanged with the server; docs/api.md describes them. */

#define UPLOAD_BATCH_MAX    20U
#define UPLOAD_REQUEST_SIZE 24576U

typedef struct
{
    const char *device; /* such as SF1 */
    const char *boot;   /* 8 hex digits, different at every power-up */
} device_id_t;

typedef struct
{
    char json[UPLOAD_REQUEST_SIZE];
    uint32_t count;         /* readings included */
    uint32_t next_sequence; /* the first reading after them */
} upload_t;

/* Write a request with the board's status, the oldest waiting readings, if any,
 * and the results of commands. Returns false if the clock has not been set yet. */
bool upload_build(upload_t *upload, const device_id_t *id, const sample_queue_t *queue, const utc_clock_t *clock,
                  const control_t *control, const system_status_t *status);

/* Take in the server's reply: forget the readings it saved and carry out its
 * commands. Returns false, changing nothing, unless it saved every reading. */
bool upload_accept(const upload_t *upload, const char *reply, size_t size, sample_queue_t *queue, control_t *control);

#endif
