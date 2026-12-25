#!/bin/sh
# Compile the code in src/ for this Mac, run its unit tests and show coverage.
# Each tests/test_*.cpp is its own program, linked with the simulated hardware.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/sdk.sh"
. "$app/mac.sh"
unity="$MCUXSDK/components/unity"
cjson="$MCUXSDK/middleware/cjson"
out="$app/build-tests"
rm -rf "$out"
mkdir -p "$out"
cd "$app"

# These come with the SDK, so their warnings are not ours to fix.
cc -std=c99 -w -c "$unity/unity.c" -o "$out/unity.o"
cc -std=c99 -w -DCJSON_NESTING_LIMIT=8 -c "$cjson/cJSON.c" -o "$out/cJSON.o"

# Each test writes its results to a file, so they can all run at once.
run_test() {
    $cxx -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -fprofile-instr-generate -fcoverage-mapping -Isrc -isystem "$unity" -isystem "$cjson" \
        src/*.cpp tests/fake_platform.cpp "tests/$1.cpp" "$out/unity.o" "$out/cJSON.o" -o "$out/$1" &&
        LLVM_PROFILE_FILE="$out/$1.profraw" "$out/$1" && touch "$out/$1.passed"
}

# The server, and the board's message code talking to it.
run_server_tests() {
    $cxx -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -Isrc -isystem "$cjson" src/*.cpp tests/fake_platform.cpp server/simulated_board.cpp "$out/cJSON.o" \
        -o "$out/simulated_board" &&
        SIMULATOR="$out/simulated_board" python3 -B server/test_server.py && touch "$out/server.passed"
}
run_server_tests >"$out/server.log" 2>&1 &

objects=
for test in tests/test_*.cpp; do
    name=$(basename "$test" .cpp)
    run_test "$name" >"$out/$name.log" 2>&1 &
    objects="${objects:+$objects -object }build-tests/$name"
done
wait
cat "$out"/*.log
for test in tests/test_*.cpp server; do
    [ -f "$out/$(basename "$test" .cpp).passed" ] || { echo "TESTS FAILED"; exit 1; }
done

xcrun llvm-profdata merge "$out"/*.profraw -o "$out/tests.profdata"
# $objects is a list of arguments, so it must be split.
xcrun llvm-cov report $objects -instr-profile="$out/tests.profdata" src/*.cpp
