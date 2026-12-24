# starfall

Firmware for the NXP FRDM-RW612, built on MCUXpresso SDK v26.12.00. It reads the
board's P3T1755 temperature sensor once a second and prints the result over USB
serial (115200 baud).

- `main.c`: hardware start-up and the main loop
- `temp_sensor.c`: reads the sensor over I2C
- `src/`: logic with no NXP code in it, so it can be tested on a Mac
- `tests/`: unit tests for `src/`
- `prj.conf`: turn SDK components on or off
- `frdmrw612/`: board, clock and pin setup (copied from the SDK's `hello_world`)

## Build

    ./build.sh                  # flash_debug
    ./build.sh flash_release

Output: `build/starfall.elf` and `build/starfall.bin`.

## Test

    ./test.sh                   # runs on the Mac, no board needed

New `.c` files must be added to `CMakeLists.txt`; `test.sh` finds them itself.

## SDK

The SDK is expected at `../mcuxsdk-26.12/mcuxsdk`; set `MCUXSDK` to override.
To recreate it:

    west init -m https://github.com/nxp-mcuxpresso/mcuxsdk-manifests.git --mr v26.12.00 mcuxsdk-26.12
    cd mcuxsdk-26.12 && west update_board --set board frdmrw612
