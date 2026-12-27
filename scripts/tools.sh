# NXP's build tools and our signing key; sourced by the other scripts.
: "${MCUX_TOOLS:=$HOME/.mcuxpressotools}"
export ARMGCC_DIR="${ARMGCC_DIR:-$MCUX_TOOLS/arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi}"
export PATH="$MCUX_TOOLS/.mcux-venv-3.12/bin:$MCUX_TOOLS/ninja-1.13.2:$MCUX_TOOLS/cmake-3.30.0-macos10.10-universal/CMake.app/Contents/bin:$PATH"
# Kept outside the project so that it cannot be committed or cleaned away.
: "${SIGNING_KEY:=$HOME/.payload-monitor/signing_key.pem}"
