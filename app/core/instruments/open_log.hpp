#ifndef OPEN_LOG_HPP
#define OPEN_LOG_HPP

#include <optional>
#include <string_view>

#include "core/interfaces/i2c_bus.hpp"

/* The SparkFun Qwiic OpenLog, DEV-15164: UR-108 data recorder. */
class OpenLog
{
public:
    enum class Result
    {
        saved,
        not_answering,
        no_card, /* or a card it cannot read: it does not say which */
        cannot_write,
    };

    constexpr explicit OpenLog(I2cBus &bus) : bus_(bus) {}

    /* Append a line to PAYLOAD.CSV on the microSD card, writing the header first
     * whenever the file has just been opened. If the line is not saved, the next
     * call opens the file again. OpenLog itself only looks for a card when it is
     * powered up. */
    Result append(const char *header, const char *line);

    /* The result in words, for the console. */
    static const char *describe(Result result);

private:
    static constexpr uint8_t address = 0x2A;

    bool write(uint8_t reg, std::string_view text);
    std::optional<uint8_t> status();
    bool write_text(std::string_view text);
    Result start(const char *header);

    I2cBus &bus_;
    bool started_ = false;
};

#endif
