#include "core/updating/updater.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace
{
constexpr const char *flash_problem = "the flash could not be written";

/* Whether the first page is that of firmware with this version, as imgtool writes it.
 * The bootloader checks the signature, but would start or skip it by this version. */
bool is_firmware(FirmwareStore::Page page, const Version &version)
{
    constexpr std::array<uint8_t, 4> magic = {0x3d, 0xb8, 0xf3, 0x96};
    constexpr size_t version_at            = 20;
    const std::array<uint8_t, 4> wanted    = {version.major, version.minor, static_cast<uint8_t>(version.revision),
                                              static_cast<uint8_t>(version.revision >> 8)};

    return std::ranges::equal(page.first<magic.size()>(), magic) &&
           std::ranges::equal(page.subspan<version_at, wanted.size()>(), wanted);
}

/* Writes a download to flash, a page at a time. */
class FirmwareWriter final : public ByteSink
{
public:
    FirmwareWriter(FirmwareStore &store, const FirmwareRelease &release) : store_(store), release_(release) {}

    bool take(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > release_.size - received_)
        {
            problem_ = "the firmware is longer than announced";
        }
        while (!bytes.empty() && (problem_ == nullptr))
        {
            const size_t filled = received_ % page_.size();
            const auto part     = bytes.first(std::min(bytes.size(), page_.size() - filled));

            std::ranges::copy(part, page_.begin() + filled);
            received_ += part.size();
            bytes = bytes.subspan(part.size());
            if (received_ % page_.size() == 0)
            {
                write_page();
            }
        }
        return problem_ == nullptr;
    }

    /* Call when everything has arrived. */
    void finish()
    {
        const size_t filled = received_ % page_.size();

        if (received_ != release_.size)
        {
            problem_ = "the firmware was cut short";
        }
        else if (filled != 0)
        {
            std::ranges::fill(std::span(page_).subspan(filled), 0xFF);
            received_ += page_.size() - filled;
            write_page();
        }
    }

    const char *problem() const { return problem_; }

private:
    void write_page()
    {
        const uint32_t offset = received_ - page_.size();

        if ((offset == 0) && !is_firmware(page_, release_.version))
        {
            problem_ = "this is not the firmware asked for";
        }
        else if (!store_.write(offset, page_))
        {
            problem_ = flash_problem;
        }
    }

    FirmwareStore &store_;
    FirmwareRelease release_;
    uint32_t received_ = 0;
    std::array<uint8_t, FirmwareStore::page_size> page_;
    const char *problem_ = nullptr;
};
} // namespace

void Updater::start(uint32_t now_ms)
{
    status_ = {.running = store_.running(), .on_trial = store_.on_trial()};
    if (status_.on_trial)
    {
        trial_.make(now_ms, trial_ms);
    }
    else
    {
        trial_.release();
    }
}

void Updater::server_reached()
{
    if (status_.on_trial && store_.confirm())
    {
        status_.on_trial = false;
        trial_.release();
    }
}

/* What went wrong, or null. */
const char *Updater::fetch(const FirmwareRelease &release)
{
    if (release.version <= status_.running)
    {
        return "the firmware is not newer";
    }
    if (release.size > store_.room())
    {
        return "the firmware is too big";
    }
    if (!store_.open())
    {
        return flash_problem;
    }

    FirmwareWriter writer(store_, release);

    if (source_.download(release.version, writer))
    {
        writer.finish();
    }
    else if (writer.problem() == nullptr)
    {
        return source_.problem();
    }
    return writer.problem();
}

void Updater::ask(const FirmwareRelease &release)
{
    wanted_         = release;
    status_.problem = nullptr;
}

void Updater::install()
{
    const auto wanted = std::exchange(wanted_, std::nullopt);

    if (wanted)
    {
        status_.problem = fetch(*wanted);
        ready_          = (status_.problem == nullptr);
    }
}

void Updater::start_next()
{
    ready_ = store_.start_next();
    if (!ready_)
    {
        status_.problem = flash_problem;
    }
}
