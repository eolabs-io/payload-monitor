#!/bin/sh
# Build the firmware: ./build.sh [config]   (default: flash_debug)
# Set BUILD_DIR to build somewhere other than build/firmware.
# Override MCUXSDK or MCUX_TOOLS if the SDK or NXP's tools live elsewhere.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/scripts/sdk.sh"
: "${MCUX_TOOLS:=$HOME/.mcuxpressotools}"
export ARMGCC_DIR="${ARMGCC_DIR:-$MCUX_TOOLS/arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi}"
export PATH="$MCUX_TOOLS/.mcux-venv-3.12/bin:$MCUX_TOOLS/ninja-1.13.2:$MCUX_TOOLS/cmake-3.30.0-macos10.10-universal/CMake.app/Contents/bin:$PATH"
cd "$MCUXSDK"
exec west build -b frdmrw612 --toolchain armgcc --config "${1:-flash_debug}" -p always "$app" -d "${BUILD_DIR:-$app/build/firmware}"
