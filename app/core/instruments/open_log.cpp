#include "core/instruments/open_log.hpp"

#include <string_view>

namespace
{
namespace reg
{
constexpr uint8_t status    = 0x01;
constexpr uint8_t open_file = 0x0B;
constexpr uint8_t write     = 0x0C;
constexpr uint8_t sync      = 0x11;
} // namespace reg

constexpr uint8_t status_card_ready = 0x01;
constexpr uint8_t status_file_open  = 0x08;
constexpr std::string_view file_name = "STARFALL.CSV";
} // namespace

bool OpenLog::write(uint8_t reg, std::string_view text)
{
    return bus_.write(address, reg, reinterpret_cast<const uint8_t *>(text.data()), text.size());
}

bool OpenLog::status_has(uint8_t wanted)
{
    uint8_t status;

    /* OpenLog prepares its answer once the request has ended, so ask, then read. */
    return write(reg::status, "") && bus_.receive(address, &status, 1U) && ((status & wanted) == wanted);
}

bool OpenLog::write_text(std::string_view text)
{
    while (!text.empty())
    {
        const std::string_view part = text.substr(0, I2cBus::write_max);

        if (!write(reg::write, part))
        {
            return false;
        }
        text.remove_prefix(part.size());
    }
    return true;
}

bool OpenLog::start(const char *header)
{
    return status_has(status_card_ready) && write(reg::open_file, file_name) && status_has(status_file_open) &&
           write_text(header);
}

bool OpenLog::append(const char *header, const char *line)
{
    /* Sync every line so that losing power costs at most one. */
    started_ = (started_ || start(header)) && write_text(line) && write(reg::sync, "");
    return started_;
}
