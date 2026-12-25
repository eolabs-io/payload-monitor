# starfall

Firmware for the NXP FRDM-RW612 in C++20, built on MCUXpresso SDK v26.12.00 (which is C). Once a
second it reads every sensor, prints the results over USB serial (115200 baud)
and appends a row to `STARFALL.CSV` on the OpenLog's microSD card.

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

[TAGS.md](TAGS.md) is the legend: what the tags mean, their units, and the wiring.

These are the default addresses; changing a jumper on a board changes them. A
missing device is reported and tried again every second.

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

## Time

The board asks an internet time server for UTC every 10 minutes. It uses the
wired port whenever that works. If there is no cable, no address or no answer,
it joins Wi-Fi instead, and leaves Wi-Fi once the wired port works again. It
notices a cable being plugged in or removed within about 30 seconds.

The wired port needs no set-up on a network that hands out addresses (DHCP), as
most do. To set up Wi-Fi as the backup:

    cp wifi_credentials.example.h wifi_credentials.h    # then edit it

Git ignores `wifi_credentials.h`. The password is built into the firmware, so
do not share a `.bin` or `.elf` made with it. Without the file there is
no backup, and everything else still works.

`utc_ms` is milliseconds since 1970, taken just before the sensors are read. It
stays empty until the first sync, and `utc_age_s` is the time since the last
one. Replies that took more than 100 ms are refused, which keeps each sync
within 50 ms of the server; the board's clock then drifts a little until the
next sync.

## Sending readings to a server

Being built: **the board does not send anything yet.** The messages, the list
of unsent readings and the commands are written and tested on a Mac, and there
is a server to receive them. [docs/api.md](docs/api.md) describes the messages.

To see it working, start the server, then a pretend board in a second terminal:

    ./server/run_server.sh
    ./server/run_simulator.sh

The first run makes a device key and an admin key in `server/keys.env`, which
git ignores. To read the latest readings, or change how often it samples:

    . server/keys.env
    curl -H "Authorization: Bearer $STARFALL_ADMIN_KEY" "http://127.0.0.1:8080/v1/samples?limit=5"
    curl -H "Authorization: Bearer $STARFALL_ADMIN_KEY" http://127.0.0.1:8080/v1/commands \
        -d '{"device": "SF1", "set_sample_interval_s": 10}'

Readings are kept in `server/starfall.db` (SQLite). The server uses plain HTTP
and answers only this computer. Before it goes on the internet it needs HTTPS in
front of it, or anyone on the way could read the keys.

## Red light

If FreeRTOS cannot start, or fails later, the board stops and blinks its red
light twice a second until it is reset. The console says where it failed.

## Layout

- `main.cpp`: starts the hardware, then the one `Starfall` object
- `starfall.h`: the whole application: every object, and how they are connected
- `recorder.cpp`: the task that takes, saves and shows samples (`Recorder`)
- `time_keeper.cpp`: the task that keeps the clock synced (`TimeKeeper`)
- `network.cpp`: both connections (`Network`), which share `ip_connection.cpp`;
  `wired_connection.cpp` and `wifi_connection.cpp` are the two kinds
- `ntp_server.cpp`: questions to a time server (`NtpServer`)
- `board_i2c_bus.cpp`, `board_timer.cpp`: I2C and delays, using the NXP SDK
- `rtos_task.h`, `network_lock.h`: FreeRTOS tasks and lwIP's lock as objects
- `fault.cpp`: what the board does if FreeRTOS fails
- `config/`: our changes to NXP's settings
- `src/`: everything with no NXP code, so it runs on a Mac. Objects here reach the
  hardware only through the interfaces `I2cBus`, `Timer`, `Connection`,
  `TimeServer` and `UtcSource`; every sensor is a `Sensor`
- `nxp_network.h`: how to include NXP's network headers from C++
- `mac.sh`: how the scripts compile C++ for the Mac
- `server/`: the server and the pretend board (Python, nothing to install)
- `TAGS.md`, `docs/legend.svg`: the tag legend
- `tests/`: unit tests for `src/`, with a simulated I2C bus; `server/` has its own
- `prj.conf`: turn SDK components on or off
- `frdmrw612/`: board, clock and pin setup (copied from the SDK)

## Build

    ./build.sh                  # flash_debug
    ./build.sh flash_release

Output: `build/starfall.elf` and `build/starfall.bin`.

## Test

    ./test.sh                   # runs on the Mac, no board needed

New `.cpp` files must be added to `CMakeLists.txt`; `test.sh` finds them itself.

## SDK

The SDK is expected at `../mcuxsdk-26.12/mcuxsdk`; set `MCUXSDK` to override.
To recreate it:

    west init -m https://github.com/nxp-mcuxpresso/mcuxsdk-manifests.git --mr v26.12.00 mcuxsdk-26.12
    cd mcuxsdk-26.12 && west update_board --set board frdmrw612
