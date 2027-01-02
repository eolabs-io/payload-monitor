# Requirements and how they are proved

What the firmware must do, and the evidence for each point. The requirements were
written down after most of the code, from what it was built to do; they are our own,
not a customer's.

- **Tests** run on a computer with `./test.sh`, and on GitHub for every push. They
  use the real code with pretend sensors, clocks and servers. They are named
  `file::test`.
- **Board checks** need the real hardware and are listed [at the end](#board-checks).

Tests alone do not prove a requirement that also names a board check. **No board
check has been done yet**, because the board has not arrived.

`tests/docs/test_requirements.py` fails if a test named here does not exist, or if a
requirement has no evidence. It cannot tell whether the evidence is good enough.

## Measuring

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-01 | Every reading is in the unit its tag names, converted as the sensor's maker says. | `test_p3t1755::test_reads_temperatures_below_zero`<br>`test_bme280::test_matches_bosch_at_room_temperature`<br>`test_bme280::test_matches_bosch_below_zero`<br>`test_ism330dhcx::test_converts_motion`<br>`test_mmc5983ma::test_converts_each_axis`<br>`test_ina228::test_converts_voltage`<br>`test_tcs3448::test_reads_light_from_dim_to_bright_on_one_scale` | B-03 |
| R-02 | A reading that is missing or impossible is reported as missing, never as a number. | `test_bme280::test_rejects_impossible_readings`<br>`test_tcs3448::test_too_much_light_is_not_a_reading`<br>`test_sample::test_csv_leaves_missing_readings_empty`<br>`test_upload::test_missing_readings_are_null` | B-04 |
| R-03 | A sensor that fails or is unplugged does not stop the others, and works again once it is back. | `test_station::test_a_sample_holds_the_readings_of_the_sensors_that_answer`<br>`test_bme280::test_recovers_from_a_failure_at_any_step`<br>`test_ism330dhcx::test_configures_again_after_a_reconnection`<br>`test_ina228::test_starts_again_after_the_sensor_loses_power`<br>`test_tcs3448::test_recovers_from_a_failure_at_any_step`<br>`test_mmc5983ma::test_recovers_from_a_failure_at_any_step` | B-04 |
| R-04 | A chip of another kind at the address of a plugged-in sensor is refused. `TT-101` is soldered on and has no such check. | `test_bme280::test_rejects_a_different_chip`<br>`test_ism330dhcx::test_rejects_a_different_chip`<br>`test_mmc5983ma::test_rejects_a_different_chip`<br>`test_ina228::test_rejects_a_different_chip`<br>`test_tcs3448::test_rejects_a_different_chip` | not needed |
| R-05 | Readings are taken every second, or at an interval from 1 second to 1 hour, without drifting. A missed one is skipped, not made up. | `test_sample_schedule::test_readings_keep_to_the_beat_even_when_one_is_late`<br>`test_sample_schedule::test_a_missed_reading_is_skipped_not_made_up`<br>`test_control::test_accepts_the_whole_range` | B-05 |

## Recording

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-06 | Every reading is written to the microSD card, under a header that matches it. | `test_open_log::test_saves_every_line_to_the_card`<br>`test_sample::test_csv_rows_line_up_with_the_header` | B-05 |
| R-07 | A missing card is reported, and recording goes on once it is back. | `test_open_log::test_reports_a_missing_card`<br>`test_open_log::test_reports_a_logger_that_does_not_answer`<br>`test_open_log::test_reopens_the_file_after_a_failure_at_any_step` | B-04 |

## Time

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-08 | Readings are stamped with UTC to within 50 ms of the time server at each sync. | `test_ntp::test_server_time_is_matched_to_the_middle_of_the_round_trip`<br>`test_ntp::test_the_slowest_accepted_round_trip`<br>`test_station::test_a_sample_is_stamped_with_when_it_began` | B-06 |
| R-09 | Time from a wrong, unsynced or unrelated source is refused. | `test_ntp::test_servers_without_good_time_are_refused`<br>`test_ntp::test_a_reply_to_something_else_is_refused`<br>`test_ntp::test_impossible_timing_is_refused` | not needed |
| R-10 | Readings from before the first sync have no UTC in the log, and get it when they are sent. | `test_station::test_a_sample_has_no_utc_before_the_first_sync`<br>`test_upload::test_readings_from_before_the_first_sync_get_their_time` | not needed |

## Network

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-11 | The board uses the wired port when it works and Wi-Fi when it does not, and goes back by itself. | `test_time_sync::test_uses_only_the_wired_port_when_it_works`<br>`test_time_sync::test_uses_wifi_when_the_cable_leads_nowhere`<br>`test_time_sync::test_returns_to_the_wired_port_and_leaves_wifi` | B-07 |
| R-12 | Nothing is sent, not even the key, until the server's certificate has been checked. | `test_https_server::test_nothing_is_sent_when_the_certificate_is_refused`<br>`test_https_server::test_refuses_a_certificate_from_a_stranger`<br>`test_https_server::test_refuses_a_certificate_for_another_name`<br>`test_https_server::test_refuses_a_certificate_outside_its_dates`<br>`test_https_server::test_refuses_every_certificate_until_the_time_is_known`<br>`test_server_url::test_the_key_is_never_sent_without_encryption` | B-08 |
| R-13 | Readings wait until the server has confirmed them, and are never counted twice. | `test_upload::test_an_unsaved_batch_is_sent_again_with_the_same_ids`<br>`test_upload::test_readings_taken_while_sending_are_kept`<br>`test_simulate::test_a_lost_reply_causes_no_gaps_or_repeats` | B-08 |
| R-14 | When too many readings wait, only the oldest are dropped, and the server is told how many. | `test_sample_queue::test_a_full_queue_drops_only_the_oldest`<br>`test_upload::test_the_status_names_problems_and_the_backlog` | not needed |
| R-15 | A server that is slow, broken or gone cannot hold the board for more than a few minutes, or 10 for a firmware download. | `test_https_server::test_gives_up_on_a_conversation_that_takes_too_long`<br>`test_https_server::test_a_reply_must_be_whole_and_fit`<br>`test_https_server::test_says_when_the_server_cannot_be_reached` | B-08 |

## Commands

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-16 | The sampling and sending intervals can be changed, and a reading asked for, from the server. | `test_control::test_changes_the_intervals`<br>`test_control::test_a_request_for_a_reading_is_taken_once`<br>`test_simulate::test_commands_are_carried_out_and_confirmed` | B-08 |
| R-17 | A command is carried out whole or not at all, and only once. | `test_control::test_a_command_is_carried_out_whole_or_not_at_all`<br>`test_control::test_a_repeated_command_is_not_carried_out_again` | not needed |
| R-18 | Unknown commands and values out of range are refused, and the server is told. | `test_control::test_rejects_bad_values`<br>`test_control::test_rejects_what_it_does_not_know`<br>`test_upload::test_command_results_are_reported_until_they_arrive` | not needed |

## Health and faults

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-19 | The board says whether it is `ok` or `degraded`, and names each part that is not working. | `test_system_status::test_all_is_well`<br>`test_system_status::test_names_each_missing_reading_by_its_tag`<br>`test_system_status::test_the_clock_must_be_set_and_recent`<br>`test_system_status::test_everything_wrong_at_once_fits` | B-04 |
| R-20 | The board reports its chip's temperature, least free memory, least free stack and last cause of a restart. | `test_health::test_names_each_reset_cause`<br>`test_health::test_reports_in_words`<br>`test_upload::test_the_status_has_the_health_of_the_chip` | B-02, B-09 |
| R-21 | If a task hangs, the console names it and the watchdog restarts the chip. | `test_watch::test_a_late_task_is_named_and_the_watchdog_starves`<br>`test_watch::test_a_task_that_never_starts_is_late_too`<br>`test_watch::test_a_late_task_cannot_take_the_restart_back` | B-09 |
| R-22 | The watchdog does not restart a board whose tasks all work. | `test_watch::test_the_watchdog_is_fed_while_every_task_keeps_its_promise`<br>`test_watch::test_a_released_task_is_never_late_until_it_promises_again`<br>`test_watch::test_promises_hold_when_the_clock_starts_again_after_49_days` | B-10 |
| R-23 | If the Supervisor cannot run, or FreeRTOS fails, the chip restarts too. | none | B-09 |

## Limits of the hardware

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-24 | The firmware starts on the board, and every sensor answers at its address. | none | B-01, B-02 |
| R-25 | Every message and log line fits in the memory set aside for it, even with the widest values. | `test_sample::test_the_widest_values_fit`<br>`test_upload::test_the_largest_request_fits`<br>`test_health::test_the_longest_report_fits` | not needed |
| R-26 | Memory and stacks do not run low in long use. | none | B-10 |
| R-27 | The chip's voltage, current and power are measured without disturbing it. | `test_ina228::test_averages_bursts_between_readings`<br>`test_ina228::test_swapped_wires_show_as_negative_current` | B-03 |
| R-28 | Every tag in the log is explained in the legend. | `test_sample::test_the_legend_explains_every_logged_tag` | not needed |

## Starting and installing

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-29 | The file flashed over USB has the bootloader and the firmware where the chip looks for them, and cannot be made from parts that do not fit. | `test_install_image::test_each_part_is_where_the_chip_looks_for_it`<br>`test_install_image::test_the_largest_bootloader_fits`<br>`test_install_image::test_an_app_without_its_whole_slot_is_refused`<br>`test_install_image::test_an_app_built_for_another_address_is_refused` | B-01 |
| R-30 | Only firmware signed with our key starts. | none | B-11 |
| R-31 | Firmware that hangs before it starts the watchdog is restarted. | none | B-12 |
| R-32 | New firmware that has not been marked as good is erased at the next start, and the firmware before it runs again. | none | B-13 |

## Updates over the network

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-33 | The server can replace the firmware with a newer version, and never with an older one. | `test_updater::test_new_firmware_is_written_whole_and_waits_to_be_started`<br>`test_updater::test_only_newer_firmware_is_installed`<br>`test_https_server::test_downloads_firmware`<br>`test_simulate::test_new_firmware_starts_on_trial_and_is_kept_once_it_reaches_the_server` | B-14 |
| R-34 | A download that is cut short, too big or something else is not started, and the server is told why. | `test_updater::test_a_file_of_another_size_is_refused`<br>`test_updater::test_a_file_that_is_something_else_is_refused`<br>`test_updater::test_the_largest_firmware_fits`<br>`test_updater::test_a_lost_connection_is_reported_and_can_be_tried_again`<br>`test_updater::test_broken_flash_is_reported`<br>`test_updater::test_asking_again_forgets_the_last_failure`<br>`test_simulate::test_an_update_that_fails_is_reported_and_changes_nothing` | B-15 |
| R-35 | New firmware that does not reach the server within 15 minutes is given up. | `test_updater::test_new_firmware_must_reach_the_server_in_time`<br>`test_updater::test_new_firmware_that_reaches_the_server_is_kept`<br>`test_updater::test_the_trial_goes_on_if_the_flash_cannot_be_written` | B-16 |
| R-36 | A command to update is confirmed before the update starts, so that the restart does not repeat it. | `test_control::test_an_update_waits_until_the_server_knows_its_command_arrived` | not needed |
| R-37 | Readings go on, with the right time, during a download. | none | B-17 |

## Showing movement

| Id | The board must do this | Tests | Board checks |
|---|---|---|---|
| R-38 | While someone watches, the board sends how it moves several times a second, and nothing extra otherwise. | `test_motion::test_a_movement_has_the_readings_there_are`<br>`test_motion::test_without_a_reading_there_is_no_movement`<br>`test_motion::test_the_server_says_whether_someone_watches`<br>`test_https_server::test_uses_a_connection_again_if_the_server_keeps_it`<br>`test_https_server::test_connects_again_if_the_server_hung_up_in_the_meantime` | B-18 |

## Board checks

Fill in the result, the date and the commit. Keep failed results and add what was done
about them.

| Id | Do | Expect | Result |
|---|---|---|---|
| B-01 | Flash `build/install.bin` at `0x08000000` and read the console. | The console starts, and no fault is shown. | waiting for the board |
| B-02 | Scan the I2C bus, and read the `Chip` line. | Every address in [TAGS.md](TAGS.md) answers, and the values are plausible. | waiting for the board |
| B-03 | Compare each sensor with a reference: a thermometer, gravity, the local air pressure, a multimeter. | Each is within its maker's stated accuracy. | waiting for the board |
| B-04 | Unplug and replug each sensor, then the microSD card, while it runs. | Its tag shows as a problem, the others go on, and it recovers. | waiting for the board |
| B-05 | Record for 1 hour at 1 second. | 3,600 rows, give or take one, with no gap over 2 seconds. | waiting for the board |
| B-06 | Compare the board's UTC with a computer's synced clock. | Within 50 ms just after a sync. | waiting for the board |
| B-07 | Pull the network cable, wait, and put it back. | Wi-Fi takes over, then the wired port again. | waiting for the board |
| B-08 | Send readings to the real server; stop it for 10 minutes; send a command. | No reading is missing or repeated, and the command is confirmed. | waiting for the board |
| B-09 | In a test build, make each task hang in turn, then the Supervisor, then fail a FreeRTOS check. | A restart within the times in the README, and the cause is `watchdog`. | waiting for the board |
| B-10 | Run for 24 hours, including slow Wi-Fi joins and a server that does not answer. | No restart, and the least free memory and stack level off. | waiting for the board |
| B-11 | Install firmware signed with another key, then firmware with one byte changed. | The bootloader refuses both. | waiting for the board |
| B-12 | In a test build, hang at the start of `main`. | A restart about 10 seconds later, again and again. | waiting for the board |
| B-13 | Write signed firmware with a higher version, made with `--pad` but not `--confirm`, to `0x08240000`, and restart twice. | It runs once; then the bootloader erases it and the first firmware runs. | waiting for the board |
| B-14 | Update over the wired port, then again to a third version over Wi-Fi, so that both places in flash are used. | Each new version runs, and `on_trial` becomes false. | waiting for the board |
| B-15 | During a download, pull the cable; then try again and cut the power. | The old firmware runs on, or starts again, and a later update works. | waiting for the board |
| B-16 | Update to firmware with a wrong `SERVER_URL`. | After about 15 minutes the board restarts with the old firmware. | waiting for the board |
| B-17 | Ask for an update that fails at the end (a `size` one too big), and compare the board's UTC with a computer's before the next sync. | No reading is missing for more than 2 seconds, and UTC is right within 50 ms. | waiting for the board |
| B-18 | Open Instruments, wait one send interval, and tilt the board by hand for 10 minutes. | The drawing follows within about half a second, no reading is missing, and the least free memory levels off. | waiting for the board |
