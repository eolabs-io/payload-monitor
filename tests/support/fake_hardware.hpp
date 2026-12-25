#ifndef FAKE_HARDWARE_HPP
#define FAKE_HARDWARE_HPP

#include <algorithm>
#include <array>
#include <cassert>

#include "core/interfaces/i2c_bus.hpp"
#include "core/interfaces/timer.hpp"

/* One pretend chip. */
struct FakeDevice
{
    bool connected = false;
    uint8_t regs[256] = {};
    uint8_t selected = 0; /* register chosen by the last write */
    /* Optional: called after each write, to imitate the device reacting. */
    void (*on_write)(uint8_t reg, const uint8_t *data, size_t size) = nullptr;
    /* Optional: answers reads instead of regs, for registers wider than a byte. */
    void (*on_read)(uint8_t reg, uint8_t *data, size_t size) = nullptr;
};

class FakeI2cBus final : public I2cBus
{
public:
    FakeDevice &device(uint8_t address) { return devices_.at(address); }

    /* Make transfer number n from now (1 is the next) fail once. */
    void fail_transfer(unsigned n) { failing_ = transfers_ + n; }
    unsigned transfer_count() const { return transfers_; }

    bool write(uint8_t address, uint8_t reg, const uint8_t *data, size_t size) override
    {
        FakeDevice &chip = device(address);

        assert(size <= write_max);
        if (!transfer(chip))
        {
            return false;
        }
        chip.selected = reg;
        for (size_t i = 0; i < size; i++)
        {
            chip.regs[static_cast<uint8_t>(reg + i)] = data[i];
        }
        if (chip.on_write != nullptr)
        {
            chip.on_write(reg, data, size);
        }
        return true;
    }

    bool read(uint8_t address, uint8_t reg, uint8_t *data, size_t size) override
    {
        FakeDevice &chip = device(address);

        chip.selected = reg;
        if (!receive(address, data, size))
        {
            return false;
        }
        if (chip.on_read != nullptr)
        {
            chip.on_read(reg, data, size);
        }
        return true;
    }

    bool receive(uint8_t address, uint8_t *data, size_t size) override
    {
        FakeDevice &chip = device(address);

        if (!transfer(chip))
        {
            return false;
        }
        for (size_t i = 0; i < size; i++)
        {
            data[i] = chip.regs[static_cast<uint8_t>(chip.selected + i)];
        }
        return true;
    }

private:
    bool transfer(const FakeDevice &chip)
    {
        transfers_++;
        return chip.connected && (transfers_ != failing_);
    }

    std::array<FakeDevice, 128> devices_ = {};
    unsigned transfers_ = 0;
    unsigned failing_ = 0;
};

class FakeTimer final : public Timer
{
public:
    void wait_ms(uint32_t milliseconds) override { elapsed_ += milliseconds; }
    int64_t uptime_ms() const override { return elapsed_; }
    uint32_t elapsed_ms() const { return static_cast<uint32_t>(elapsed_); }

private:
    int64_t elapsed_ = 0;
};

#endif
