#include "openlog.h"

#include "platform.h"

#include <string.h>

#define ADDRESS       0x2AU
#define REG_STATUS    0x01U
#define REG_OPEN_FILE 0x0BU
#define REG_WRITE     0x0CU
#define REG_SYNC      0x11U

#define STATUS_CARD_READY 0x01U
#define STATUS_FILE_OPEN  0x08U

static const char file_name[] = "STARFALL.CSV";

static bool status_has(uint8_t wanted)
{
    uint8_t status;

    /* OpenLog prepares its answer once the request has ended, so ask, then read. */
    return i2c_write(ADDRESS, REG_STATUS, NULL, 0U) && i2c_receive(ADDRESS, &status, 1U) &&
           ((status & wanted) == wanted);
}

static bool write_text(const char *text)
{
    size_t left = strlen(text);

    while (left > 0U)
    {
        const size_t size = (left < I2C_WRITE_MAX) ? left : I2C_WRITE_MAX;

        if (!i2c_write(ADDRESS, REG_WRITE, (const uint8_t *)text, size))
        {
            return false;
        }
        text += size;
        left -= size;
    }
    return true;
}

static bool start(const char *header)
{
    return status_has(STATUS_CARD_READY) &&
           i2c_write(ADDRESS, REG_OPEN_FILE, (const uint8_t *)file_name, sizeof file_name - 1U) &&
           status_has(STATUS_FILE_OPEN) && write_text(header);
}

bool openlog_append(openlog_t *log, const char *header, const char *line)
{
    /* Sync every line so that losing power costs at most one. */
    log->started = (log->started || start(header)) && write_text(line) && i2c_write(ADDRESS, REG_SYNC, NULL, 0U);
    return log->started;
}
