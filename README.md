# payload-monitor

Firmware for the NXP FRDM-RW612 in C++20, built on MCUXpresso SDK v26.12.00 (which is C). Once a
second it reads every sensor, prints the results over USB serial (115200 baud)
and appends a row to `PAYLOAD.CSV` on the OpenLog's microSD card.

## Devices

All share one I2C bus: FLEXCOMM2, SDA on GPIO_16, SCL on GPIO_17, 3.3 V.

| Tags | Device | Measures | Address |
|---|---|---|---|
| `TT-101` | P3T1755 (on the board) | temperature | `0x48` |
| `TT-102`, `PT-103`, `MT-104` | BME280, SparkFun SEN-15440 | temperature, pressure, humidity | `0x77` |
| `VT-105`, `ST-106` | ISM330DHCX, SparkFun SEN-19895 | acceleration, rotation | `0x6B` |
| `XT-107` | MMC5983MA, SparkFun SEN-19895 | magnetic field | `0x30` |
| `UR-108` | Qwiic OpenLog, SparkFun DEV-15164 | (logs to microSD) | `0x2A` |
| `AT-109` | TCS3448, Adafruit 6525 | light in 12 colour bands and clear | `0x59` |
| `ET-110`, `IT-111`, `JT-112` | INA228, Adafruit 5832 | the RW612 chip's voltage, current and power | `0x40` |

[docs/TAGS.md](docs/TAGS.md) is the legend: what the tags mean, their units, and the wiring.

These are the default addresses; changing a jumper on a board changes them. A
missing device is reported and tried again every second.

The `UR-108` console line says `saved`, or what is wrong: `not answering`, `no card, or card
not readable`, or `cannot write to card`. OpenLog looks for a card only when it is powered
up. Without one it flashes its red light three times, over and over, until it is powered up
again with a FAT16 or FAT32 card in it.

Each power-up or reconnection writes the CSV header again, which marks where a
new run begins. The magnetometer is not corrected for nearby metal.

## Measuring the chip's power

The Adafruit 5832 takes the place of jumper `JP9` (`IDD_MCU`), so that the RW612
chip's supply flows through it. With the board unplugged:

1. Close the `VBUS` jumper on the back of the 5832 with solder, or run a wire
   from `VBUS` to `VIN+`. Without it `ET-110` and `JT-112` are wrong.
2. Take the jumper off `JP9`. Its supply pin is the one that a meter shows is
   connected to `J2` pin 16 (3.3 V).
3. Wire `VIN+` to the supply pin and `VIN-` to the other pin, with short wires.
4. Plug the 5832 into the Qwiic chain.

If `IT-111` is negative, swap `VIN+` and `VIN-`. To stop measuring, remove the
wires and put the jumper back; the board does not run with `JP9` open.

This leaves out the Ethernet chip, flash, LEDs, debugger and sensors.

## Status

The last console line of each round is the state of the whole board: `ok`, or
`degraded` and what is wrong, such as `degraded XT-107, clock`. The messages to
the server carry it too; [docs/api.md](docs/api.md) lists what it holds.

The `Chip` line above it is the health of the RW612: its own temperature, the
least free memory and the least free stack since the last restart, and what
caused that restart. They do not affect `ok` or `degraded`.

## Time

The board asks an internet time server for UTC every 10 minutes. It uses the
wired port whenever that works. If there is no cable, no address or no answer,
it joins Wi-Fi instead, and leaves Wi-Fi once the wired port works again. It
notices a cable being plugged in or removed within about 30 seconds.

The wired port needs no set-up on a network that hands out addresses (DHCP), as
most do. To set up Wi-Fi as the backup:

    cp config/wifi_credentials.example.h config/wifi_credentials.h    # then edit it

Git ignores `config/wifi_credentials.h`. The password is built into the firmware, so
do not share a `.bin` or `.elf` made with it. Without the file there is
no backup, and everything else still works.

`utc_ms` is milliseconds since 1970, taken just before the sensors are read. It
stays empty until the first sync, and `utc_age_s` is the time since the last
one. Replies that took more than 100 ms are refused, which keeps each sync
within 50 ms of the server; the board's clock then drifts a little until the
next sync.

## Sending readings to a server

The server is a separate project, `payload-monitor-ui` (`../../payload-monitor-ui`).
Every 10 seconds the board sends its new readings to `<SERVER_URL>/v1/samples`
over HTTPS, and collects any commands. [docs/api.md](docs/api.md) describes the
messages. To set it up, then build and flash:

    cp config/server_credentials.example.h config/server_credentials.h    # then edit it

`SERVER_URL` is the server's address, such as `https://readings.example.com`; a
port and a path may follow. `DEVICE_KEY` is `PAYLOAD_MONITOR_DEVICE_KEY` from the
server's `.env`. Git ignores the file, but the key is built into the
firmware, so do not share a `.bin` or `.elf` made with it. Without the file
nothing is sent, and everything else still works.

While someone has the Instruments page open, the board also sends how it moves, about six
times a second over the same connection. Those movements are only shown, not stored.

The board sends nothing, not even the key, until it knows the time and has
checked the server's certificate. It trusts certificates from Let's Encrypt,
Google, Amazon and DigiCert; for any other, add its root certificate to
`config/root_certificates.hpp`. The server must accept TLS 1.2.

The `Server` line on the console says how the last attempt went. Unsent
readings wait in memory, up to 1000 of them, and are lost if the power goes; the
microSD card has them all.

### Without a board

`simulator/` is a pretend board: the real message code from `app/core/` with
made-up readings. `./simulate.sh` in `payload-monitor-ui` builds it and sends its
readings to the server running on this computer.

## When the software hangs

The chip's own watchdog restarts it unless it is fed at least every 10 seconds.
A task called Supervisor feeds it, but only while the other three tasks keep the
promises they make about when they will next be heard from:

| Task | Longest silence before a restart |
|---|---|
| Recorder (sensors, microSD, console) | 1 minute, plus up to 1 second between readings |
| TimeKeeper (network, time) | 5 minutes while it syncs, because joining Wi-Fi can be slow; otherwise 90 seconds |
| Sender (our server) | 5 minutes while it sends; 12 minutes while it downloads firmware; otherwise 1 minute more than the send interval |

The console names the task that stopped, and the restart comes about 10 seconds
later. New firmware that must still reach the server is watched in the same way. If the Supervisor itself cannot run, the chip restarts too. The bootloader starts the
watchdog, so this also covers firmware that hangs before it gets that far. The next status
then has the cause `watchdog` ([docs/api.md](docs/api.md)). Readings that were
waiting to be sent are lost; the microSD card has them.

A server that keeps the board busy does not cause a restart: the board hangs up
after 2 minutes.

If FreeRTOS cannot start, or fails later, the board blinks its red light twice a
second and says on the console where it failed, until the watchdog restarts it. If it
cannot start at all, this repeats.

None of this has run on a board yet. A debugger that pauses the chip for more than
10 seconds may cause a restart.

## Layout

    app/                    our C++ code
      main.cpp              starts the hardware, then the one PayloadMonitor object
      payload_monitor.hpp   every object, and how they are connected: start here
      core/                 no NXP or FreeRTOS code, so it also runs on a computer
        interfaces/         what core needs from the board: I2cBus, Timer, ...
        instruments/        one class per chip, named by its tags
        sampling/           readings: taking, holding and formatting them
        timekeeping/        UTC from a time server
        messaging/          messages to and from our server
        updating/           replacing the firmware
        watching/           noticing that a task has hung
      hal/                  the same interfaces, built on NXP's drivers
        network/            the wired port, Wi-Fi, time server and our server
      tasks/                what FreeRTOS runs: Recorder, TimeKeeper, Sender and Supervisor
    board/                  NXP's C files for this board: pins, clocks, console, memory layout
    bootloader/             what we add to NXP's bootloader: our key and the watchdog
    config/                 settings: Wi-Fi, our server, encryption and FreeRTOS
    cmake/                  compiler and linker options
    tests/                  tests, in the same folders as app/
    simulator/              a pretend board, for a computer
    scripts/                shared by the .sh files
    docs/                   requirements, the tag legend, the server's messages and
                            post-quantum readiness
    build/                  everything that is built; git ignores it

Code in `core/` never includes anything from `hal/` or `tasks/`. Our C++ headers
end in `.hpp`; `.h` means C can read it too.

NXP's drivers, FreeRTOS and network software are not here: they stay in the SDK,
next to this folder. The SDK needs `CMakeLists.txt`, `Kconfig` and `prj.conf` (which of its parts to
use) to be at the top. `example.yml` describes the project to NXP's tools; the
build does not need it.

## Build

    ./build.sh                  # flash_debug
    ./build.sh flash_release

Output: `build/install.bin`, the bootloader and the signed firmware in one file. Flash it at
`0x08000000`. The parts are in `build/bootloader/` and `build/firmware/`;
`payload_monitor.bin` does not start without the bootloader.

## Bootloader and signing

The chip starts NXP's bootloader (MCUboot, from the SDK), which starts the firmware only if
it was signed with our key.

| Address | Size | What |
|---|---|---|
| `0x08000000` | 256 KB | bootloader |
| `0x08040000` | 2 MB | firmware |
| `0x08240000` | 2 MB | room for an update |

The build needs the signing key at `~/.payload-monitor/signing_key.pem` (set `SIGNING_KEY`
to override). **Back it up, and never share it.** Without it, boards already installed can
only be changed over USB, and anyone who has it can sign firmware for them. Its public half is
`bootloader/public_key.c`. To start afresh with a new key, for which every board must be
flashed over USB again:

    scripts/signing_key.sh

### Updates over the network

The build also makes `build/update.bin`, the same firmware for the server to send. The board
downloads it when told to, restarts with it, and goes back to the old one unless the new one
reaches the server within 15 minutes. [docs/api.md](docs/api.md#firmware) has the
details, and the README of `payload-monitor-ui` says how to release a version and send it to a
board. None of this has run on a board yet.

`update.bin` contains the Wi-Fi password and the device key, so do not share it.

The version is in `config/version.txt`. Of two firmwares the bootloader starts the one with
the higher version, so raise it for every release.

Signing does not stop someone who holds the board: they can replace the bootloader too.

[docs/post-quantum.md](docs/post-quantum.md) says what a quantum computer would mean for the
signature and the connection to the server, and what would have to change.

## Test

    ./test.sh                   # on macOS or Linux, no board needed

It fails if a test fails or if any of `app/core/` is not covered. Linux needs Clang and
LLVM (on Ubuntu, `apt install clang llvm`) and Python. Without the SDK, fetch the few
files the tests use:

    scripts/get_test_sdk.sh /some/folder
    MCUXSDK=/some/folder ./test.sh

[docs/requirements.md](docs/requirements.md) lists what the firmware must do and which test
or board check proves it. Update it when a test is renamed or a requirement changes.

GitHub runs the tests this way on every push to `main` and every pull request
(`.github/workflows/ci.yml`). It does not build the firmware; run `./build.sh` for that.

New `.cpp` files must be added to `app/app_files.cmake`; `test.sh` finds them itself.

## SDK

The SDK is expected at `../mcuxsdk-26.12/mcuxsdk`; set `MCUXSDK` to override.
To recreate it:

    west init -m https://github.com/nxp-mcuxpresso/mcuxsdk-manifests.git --mr v26.12.00 mcuxsdk-26.12
    cd mcuxsdk-26.12 && west update_board --set board frdmrw612
