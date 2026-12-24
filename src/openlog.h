#ifndef OPENLOG_H
#define OPENLOG_H

#include <stdbool.h>

/* Zero-initialise before first use. */
typedef struct
{
    bool started;
} openlog_t;

/* SparkFun DEV-15164. Appends a line to STARFALL.CSV on the microSD card,
 * writing the header first whenever the file has just been opened. Returns
 * false if there is no logger or no card; the next call opens it again. */
bool openlog_append(openlog_t *log, const char *header, const char *line);

#endif
