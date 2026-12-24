#ifndef UR108_H
#define UR108_H

#include <stdbool.h>

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
} ur108_t;

/* UR-108 data recorder: SparkFun Qwiic OpenLog, DEV-15164. Appends a line to STARFALL.CSV on the microSD card,
 * writing the header first whenever the file has just been opened. Returns
 * false if there is no logger or no card; the next call opens it again. */
bool ur108_append(ur108_t *log, const char *header, const char *line);

#endif
