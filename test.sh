#!/bin/sh
# Compile the code in src/ for this Mac, run its unit tests and show coverage.
# Each tests/test_*.c is its own program, linked with the simulated hardware.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/sdk.sh"
unity="$MCUXSDK/components/unity"
out="$app/build-tests"
rm -rf "$out"
mkdir -p "$out"
cd "$app"

# Unity is NXP's copy, so its own warnings are not ours to fix.
cc -std=c99 -w -c "$unity/unity.c" -o "$out/unity.o"

failed=0
objects=
for test in tests/test_*.c; do
    name=$(basename "$test" .c)
    cc -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -fprofile-instr-generate -fcoverage-mapping -Isrc -isystem "$unity" \
        src/*.c tests/fake_platform.c "$test" "$out/unity.o" -o "$out/$name"
    LLVM_PROFILE_FILE="$out/$name.profraw" "$out/$name" || failed=1
    objects="${objects:+$objects -object }build-tests/$name"
done
[ "$failed" -eq 0 ] || { echo "TESTS FAILED"; exit 1; }

xcrun llvm-profdata merge "$out"/*.profraw -o "$out/tests.profdata"
# $objects is a list of arguments, so it must be split.
xcrun llvm-cov report $objects -instr-profile="$out/tests.profdata" src/*.c
