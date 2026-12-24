# starfall

Empty firmware project for the NXP FRDM-RW612, built on MCUXpresso SDK v26.12.00.

- `main.c`: your code goes here
- `prj.conf`: turn SDK components on or off
- `frdmrw612/`: board, clock and pin setup (copied from the SDK's `hello_world`)

## Build

    ./build.sh                  # flash_debug
    ./build.sh flash_release

Output: `build/starfall.elf` and `build/starfall.bin`.

The SDK is expected at `../mcuxsdk-26.12/mcuxsdk`; set `MCUXSDK` to override.
To recreate it:

    west init -m https://github.com/nxp-mcuxpresso/mcuxsdk-manifests.git --mr v26.12.00 mcuxsdk-26.12
    cd mcuxsdk-26.12 && west update_board --set board frdmrw612
