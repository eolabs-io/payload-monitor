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
constexpr std::string_view file_name = "PAYLOAD.CSV";
} // namespace

bool OpenLog::write(uint8_t reg, std::string_view text)
{
    return bus_.write(address, reg, reinterpret_cast<const uint8_t *>(text.data()), text.size());
}

std::optional<uint8_t> OpenLog::status()
{
    uint8_t status;

    /* OpenLog prepares its answer once the request has ended, so ask, then read. */
    if (!write(reg::status, "") || !bus_.receive(address, &status, 1U))
    {
        return std::nullopt;
    }
    return status;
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

OpenLog::Result OpenLog::start(const char *header)
{
    const auto before = status();

    if (!before)
    {
        return Result::not_answering;
    }
    if ((*before & status_card_ready) == 0U)
    {
        return Result::no_card;
    }

    const auto after = write(reg::open_file, file_name) ? status() : std::nullopt;

    if (after && ((*after & status_file_open) == 0U))
    {
        return Result::cannot_write;
    }
    return (after && write_text(header)) ? Result::saved : Result::not_answering;
}

OpenLog::Result OpenLog::append(const char *header, const char *line)
{
    Result result = started_ ? Result::saved : start(header);

    /* Sync every line so that losing power costs at most one. */
    if ((result == Result::saved) && !(write_text(line) && write(reg::sync, "")))
    {
        result = Result::not_answering;
    }
    started_ = result == Result::saved;
    return result;
}

const char *OpenLog::describe(Result result)
{
    constexpr const char *names[] = {"saved", "not answering", "no card, or card not readable",
                                     "cannot write to card"};

    return names[static_cast<size_t>(result)];
}
