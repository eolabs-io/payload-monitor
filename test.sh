#!/bin/sh
# Compile the code in src/ for this Mac, run its unit tests and show coverage.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/sdk.sh"
unity="$MCUXSDK/components/unity"
out="$app/build-tests"
mkdir -p "$out"
cd "$app"

# Unity is NXP's copy, so its own warnings are not ours to fix.
cc -std=c99 -w -c "$unity/unity.c" -o "$out/unity.o"
cc -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=all \
    -fprofile-instr-generate -fcoverage-mapping -Isrc -isystem "$unity" \
    src/*.c tests/*.c "$out/unity.o" -o "$out/tests"
LLVM_PROFILE_FILE="$out/tests.profraw" "$out/tests"
xcrun llvm-profdata merge "$out/tests.profraw" -o "$out/tests.profdata"
xcrun llvm-cov report "$out/tests" -instr-profile="$out/tests.profdata" src/*.c
