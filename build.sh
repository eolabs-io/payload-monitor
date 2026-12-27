#!/bin/sh
# Build the bootloader and the firmware, sign the firmware, and join them into one file
# to flash over USB: ./build.sh [config]   (default: flash_debug)
# Set BUILD_DIR to build somewhere other than build/.
# Override MCUXSDK, MCUX_TOOLS or SIGNING_KEY if they live elsewhere.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/scripts/sdk.sh"
. "$app/scripts/tools.sh"
config=${1:-flash_debug}
out=${BUILD_DIR:-$app/build}
mkdir -p "$out"

# Check the key first: boards would refuse the firmware, and a build takes a while.
[ -f "$SIGNING_KEY" ] || { echo "No signing key at $SIGNING_KEY, see README" >&2; exit 1; }
imgtool getpub -k "$SIGNING_KEY" | cmp -s - "$app/bootloader/public_key.c" ||
    { echo "$SIGNING_KEY does not match bootloader/public_key.c" >&2; exit 1; }

# build source folder: the output goes to a folder and a log with that name.
build() {
    (cd "$MCUXSDK" && west build -b frdmrw612 --toolchain armgcc --config "$config" -p always "$1" -d "$out/$2") \
        >"$out/$2.log" 2>&1
}
rm -f "$out/install.bin"
build "$app/bootloader" bootloader &
bootloader=$!
failed=
build "$app" firmware || failed=1
wait "$bootloader" || failed=1
cat "$out/bootloader.log" "$out/firmware.log"
[ -z "$failed" ] || { echo "BUILD FAILED" >&2; exit 1; }

# "confirm" marks this copy as good; one that is not is erased at the second start.
signed="$out/firmware/payload_monitor.signed.bin"
imgtool sign --key "$SIGNING_KEY" --version "$(cat "$app/config/version.txt")" --align 4 \
    --header-size 0x400 --pad-header --slot-size 0x200000 --pad --confirm \
    "$out/firmware/payload_monitor.bin" "$signed"
imgtool verify -k "$SIGNING_KEY" "$signed"
python3 -B "$app/scripts/install_image.py" "$out/bootloader/bootloader.bin" "$signed" "$out/install.bin"

# The same firmware for the server to send: smaller, and not yet marked as good.
imgtool sign --key "$SIGNING_KEY" --version "$(cat "$app/config/version.txt")" --align 4 \
    --header-size 0x400 --pad-header --slot-size 0x200000 "$out/firmware/payload_monitor.bin" "$out/update.bin"
echo "Flash $out/install.bin at 0x08000000, or send $out/update.bin over the network"
