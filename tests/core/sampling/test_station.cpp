#include "core/instruments/mmc5983ma.hpp"
#include "core/instruments/p3t1755.hpp"
#include "core/sampling/station.hpp"
#include "support/fake_hardware.hpp"
extern "C" {
#include "unity.h"
}

namespace
{
class FakeUtc final : public UtcSource
{
public:
    std::optional<UtcClock> clock() const override { return now; }
    std::optional<UtcClock> now;
};

/* Takes a while, and notes when it was read. */
class SlowSensor final : public Sensor
{
public:
    explicit SlowSensor(Timer &timer) : timer_(timer) {}
    void read_into(Sample &sample) override
    {
        timer_.wait_ms(700);
        sample.tt101_millicelsius = static_cast<int32_t>(timer_.uptime_ms());
    }

private:
    Timer &timer_;
};

FakeI2cBus bus;
FakeTimer timer;
FakeUtc utc;
} // namespace

extern "C" void setUp(void)
{
    bus = {};
    timer = {};
    utc.now.reset();
}
extern "C" void tearDown(void) {}

static void test_a_sample_holds_the_readings_of_the_sensors_that_answer(void)
{
    P3t1755 p3t1755{bus};
    Mmc5983ma mmc5983ma{bus, timer};
    Sensor *const sensors[] = {&p3t1755, &mmc5983ma};

    bus.device(0x48).connected = true;
    bus.device(0x48).regs[0] = 0x19;
    const Sample sample = Station{sensors, timer, utc}.take_sample();
    TEST_ASSERT_EQUAL_INT32(25000, sample.tt101_millicelsius.value_or(-1));
    TEST_ASSERT_FALSE(sample.xt107_nanotesla.has_value());
}

static void test_a_sample_is_stamped_with_when_it_began(void)
{
    SlowSensor first{timer};
    SlowSensor second{timer};
    Sensor *const sensors[] = {&first, &second};

    timer.wait_ms(65000);
    utc.now = UtcClock{1798070400000LL, 5000};
    const Sample sample = Station{sensors, timer, utc}.take_sample();
    TEST_ASSERT_EQUAL_INT32(66400, sample.tt101_millicelsius.value_or(-1));
    TEST_ASSERT_TRUE(sample.uptime_ms == 65000);
    TEST_ASSERT_TRUE(sample.utc.has_value());
    TEST_ASSERT_TRUE(sample.utc->ms == 1798070465000LL);
    TEST_ASSERT_EQUAL_INT32(60, sample.utc->age_s);
}

static void test_a_sample_has_no_utc_before_the_first_sync(void)
{
    const Sample sample = Station{{}, timer, utc}.take_sample();
    TEST_ASSERT_FALSE(sample.utc.has_value());
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_a_sample_holds_the_readings_of_the_sensors_that_answer, __LINE__);
    RUN_EXAMPLE(test_a_sample_is_stamped_with_when_it_began, __LINE__);
    RUN_EXAMPLE(test_a_sample_has_no_utc_before_the_first_sync, __LINE__);
    return UnityEnd();
}
