extern "C" {
#include "unity.h"
}
#include "core/updating/updater.hpp"

#include <algorithm>
#include <optional>
#include <string>

namespace
{
constexpr uint32_t trial_ms = 15 * 60 * 1000;

class FakeStore final : public FirmwareStore
{
public:
    Version running() const override { return {1, 2, 3}; }
    bool on_trial() const override { return trial; }
    bool confirm() override
    {
        confirmations++;
        return !broken;
    }
    uint32_t room() const override { return 1000; }
    bool open() override
    {
        flash.clear();
        opened++;
        return !broken;
    }
    bool write(uint32_t offset, Page page) override
    {
        TEST_ASSERT_EQUAL_UINT32(flash.size(), offset); /* in order, with no gaps */
        flash.append(page.begin(), page.end());
        return offset != broken_offset;
    }
    bool start_next() override
    {
        starts++;
        return !broken;
    }

    bool trial  = false;
    bool broken = false;
    std::optional<uint32_t> broken_offset;
    std::string flash;
    int opened        = 0;
    int confirmations = 0;
    int starts        = 0;
};

class FakeSource final : public FirmwareSource
{
public:
    bool download(const Version &version, ByteSink &sink) override
    {
        asked_for = version.text().c_str();
        for (size_t at = 0; at < file.size(); at += piece)
        {
            const auto part = std::string_view(file).substr(at, piece);

            if (!sink.take({reinterpret_cast<const uint8_t *>(part.data()), part.size()}))
            {
                return false;
            }
        }
        return !lost;
    }
    const char *problem() const override { return "the connection was lost"; }

    std::string file;
    std::string asked_for;
    size_t piece = 100;
    bool lost    = false;
};

/* Firmware as imgtool makes it, as far as the board looks. */
std::string firmware(size_t size, std::string version = std::string("\x01\x03\x00\x00", 4))
{
    std::string file = std::string("\x3d\xb8\xf3\x96", 4) + std::string(16, 'h') + version;

    while (file.size() < size)
    {
        file += static_cast<char>('a' + (file.size() % 26));
    }
    return file;
}

std::optional<FakeStore> store;
std::optional<FakeSource> source;
std::optional<Promise> trial;
std::optional<Updater> updater;

const FirmwareRelease release = {{1, 3, 0}, 600};

void start(bool on_trial = false)
{
    store.emplace();
    source.emplace();
    trial.emplace();
    store->trial = on_trial;
    source->file = firmware(release.size);
    updater.emplace(*store, *source, *trial);
    updater->start(0);
}

void install(const FirmwareRelease &wanted)
{
    updater->ask(wanted);
    updater->install();
}

void expect_problem(const char *problem, const FirmwareRelease &wanted = release)
{
    install(wanted);
    TEST_ASSERT_EQUAL_STRING(problem, updater->status().problem);
    TEST_ASSERT_FALSE(updater->ready());
}
} // namespace

extern "C" void setUp(void) { start(); }
extern "C" void tearDown(void) {}

static void test_new_firmware_is_written_whole_and_waits_to_be_started(void)
{
    for (const size_t piece : {1u, 100u, 256u, 599u, 600u})
    {
        start();
        source->piece = piece;
        install(release);
        TEST_ASSERT_EQUAL_STRING("1.3.0", source->asked_for.c_str());
        TEST_ASSERT_EQUAL_UINT32(768, store->flash.size()); /* whole pages */
        TEST_ASSERT_TRUE(store->flash == source->file + std::string(168, '\xff'));
        TEST_ASSERT_TRUE(updater->status().problem == nullptr);
        TEST_ASSERT_TRUE(updater->ready());
        TEST_ASSERT_EQUAL_INT(0, store->starts);
        updater->start_next();
        TEST_ASSERT_EQUAL_INT(1, store->starts);
    }
}

/* Otherwise the server would think that the next try had failed too. */
static void test_asking_again_forgets_the_last_failure(void)
{
    source->lost = true;
    expect_problem("the connection was lost");
    updater->ask(release);
    TEST_ASSERT_TRUE(updater->status().problem == nullptr);
    TEST_ASSERT_EQUAL_INT(1, store->opened);
}

static void test_firmware_is_installed_once_each_time_it_is_asked_for(void)
{
    updater->install();
    TEST_ASSERT_EQUAL_INT(0, store->opened);
    updater->ask(release);
    TEST_ASSERT_TRUE(updater->asked());
    updater->install();
    TEST_ASSERT_FALSE(updater->asked());
    updater->install();
    TEST_ASSERT_EQUAL_INT(1, store->opened);
}

static void test_firmware_that_ends_with_a_page_has_nothing_added(void)
{
    source->file = firmware(512);
    install({release.version, 512});
    TEST_ASSERT_TRUE(store->flash == source->file);
    TEST_ASSERT_TRUE(updater->ready());
}

static void test_the_largest_firmware_fits(void)
{
    source->file = firmware(1000);
    install({release.version, 1000});
    TEST_ASSERT_TRUE(updater->ready());
    start();
    expect_problem("the firmware is too big", {release.version, 1001});
    TEST_ASSERT_EQUAL_INT(0, store->opened);
}

static void test_only_newer_firmware_is_installed(void)
{
    expect_problem("the firmware is not newer", {{1, 2, 3}, 600});
    expect_problem("the firmware is not newer", {{1, 2, 2}, 600});
    TEST_ASSERT_EQUAL_INT(0, store->opened);
    TEST_ASSERT_EQUAL_STRING("", source->asked_for.c_str());
}

static void test_a_file_of_another_size_is_refused(void)
{
    source->file = firmware(599);
    expect_problem("the firmware was cut short");
    source->file = firmware(601);
    expect_problem("the firmware is longer than announced");
    source->file = "";
    expect_problem("the firmware was cut short");
}

static void test_a_file_that_is_something_else_is_refused(void)
{
    source->file = std::string(600, 'x');
    expect_problem("this is not the firmware asked for");
    source->file = firmware(600);
    source->file[3] = 'x'; /* the right version, but not firmware */
    expect_problem("this is not the firmware asked for");
    source->file = firmware(600, std::string("\x01\x02\x03\x00", 4)); /* 1.2.3 */
    expect_problem("this is not the firmware asked for");
    TEST_ASSERT_EQUAL_STRING("", store->flash.c_str());
}

static void test_the_whole_version_is_compared(void)
{
    const FirmwareRelease wide = {{2, 0, 0x1234}, 600};

    source->file = firmware(600, std::string("\x02\x00\x34\x12", 4));
    install(wide);
    TEST_ASSERT_TRUE(updater->ready());
    source->file = firmware(600, std::string("\x02\x00\x34\x13", 4));
    expect_problem("this is not the firmware asked for", wide);
}

static void test_a_lost_connection_is_reported_and_can_be_tried_again(void)
{
    source->lost = true;
    expect_problem("the connection was lost");
    source->lost = false;
    install(release);
    TEST_ASSERT_TRUE(updater->status().problem == nullptr);
    TEST_ASSERT_TRUE(updater->ready());
}

static void test_broken_flash_is_reported(void)
{
    store->broken_offset = 256;
    expect_problem("the flash could not be written");
    store->broken_offset = 512; /* the page that is filled up */
    expect_problem("the flash could not be written");
    store->broken = true;
    expect_problem("the flash could not be written");
    TEST_ASSERT_EQUAL_STRING("", store->flash.c_str());
}

static void test_firmware_that_cannot_be_started_is_given_up(void)
{
    install(release);
    store->broken = true;
    updater->start_next();
    TEST_ASSERT_EQUAL_STRING("the flash could not be written", updater->status().problem);
    TEST_ASSERT_FALSE(updater->ready());
}

static void test_firmware_that_is_not_new_has_no_trial(void)
{
    TEST_ASSERT_FALSE(trial->is_broken(trial_ms * 2));
    TEST_ASSERT_FALSE(updater->status().on_trial);
    TEST_ASSERT_TRUE((updater->status().running == Version{1, 2, 3}));
    updater->server_reached();
    TEST_ASSERT_EQUAL_INT(0, store->confirmations);
}

static void test_new_firmware_must_reach_the_server_in_time(void)
{
    start(true);
    TEST_ASSERT_TRUE(updater->status().on_trial);
    TEST_ASSERT_FALSE(trial->is_broken(trial_ms));
    TEST_ASSERT_TRUE(trial->is_broken(trial_ms + 1));
}

static void test_new_firmware_that_reaches_the_server_is_kept(void)
{
    start(true);
    updater->server_reached();
    updater->server_reached();
    TEST_ASSERT_EQUAL_INT(1, store->confirmations);
    TEST_ASSERT_FALSE(updater->status().on_trial);
    TEST_ASSERT_FALSE(trial->is_broken(trial_ms + 1));
}

static void test_the_trial_goes_on_if_the_flash_cannot_be_written(void)
{
    start(true);
    store->broken = true;
    updater->server_reached();
    TEST_ASSERT_TRUE(updater->status().on_trial);
    TEST_ASSERT_TRUE(trial->is_broken(trial_ms + 1));
}

int main(void)
{
    UnityBegin();
    RUN_EXAMPLE(test_new_firmware_is_written_whole_and_waits_to_be_started, __LINE__);
    RUN_EXAMPLE(test_asking_again_forgets_the_last_failure, __LINE__);
    RUN_EXAMPLE(test_firmware_is_installed_once_each_time_it_is_asked_for, __LINE__);
    RUN_EXAMPLE(test_firmware_that_ends_with_a_page_has_nothing_added, __LINE__);
    RUN_EXAMPLE(test_the_largest_firmware_fits, __LINE__);
    RUN_EXAMPLE(test_only_newer_firmware_is_installed, __LINE__);
    RUN_EXAMPLE(test_a_file_of_another_size_is_refused, __LINE__);
    RUN_EXAMPLE(test_a_file_that_is_something_else_is_refused, __LINE__);
    RUN_EXAMPLE(test_the_whole_version_is_compared, __LINE__);
    RUN_EXAMPLE(test_a_lost_connection_is_reported_and_can_be_tried_again, __LINE__);
    RUN_EXAMPLE(test_broken_flash_is_reported, __LINE__);
    RUN_EXAMPLE(test_firmware_that_cannot_be_started_is_given_up, __LINE__);
    RUN_EXAMPLE(test_firmware_that_is_not_new_has_no_trial, __LINE__);
    RUN_EXAMPLE(test_new_firmware_must_reach_the_server_in_time, __LINE__);
    RUN_EXAMPLE(test_new_firmware_that_reaches_the_server_is_kept, __LINE__);
    RUN_EXAMPLE(test_the_trial_goes_on_if_the_flash_cannot_be_written, __LINE__);
    return UnityEnd();
}
