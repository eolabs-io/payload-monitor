#ifndef OPEN_LOG_HPP
#define OPEN_LOG_HPP

#include <string_view>

#include "core/interfaces/i2c_bus.hpp"

/* The SparkFun Qwiic OpenLog, DEV-15164: UR-108 data recorder. */
class OpenLog
{
public:
    constexpr explicit OpenLog(I2cBus &bus) : bus_(bus) {}

    /* Append a line to STARFALL.CSV on the microSD card, writing the header first
     * whenever the file has just been opened. Returns false if there is no logger
     * or no card; the next call opens it again. */
    bool append(const char *header, const char *line);

private:
    static constexpr uint8_t address = 0x2A;

    bool write(uint8_t reg, std::string_view text);
    bool status_has(uint8_t wanted);
    bool write_text(std::string_view text);
    bool start(const char *header);

    I2cBus &bus_;
    bool started_ = false;
};

#endif
