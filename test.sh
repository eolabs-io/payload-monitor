#!/bin/sh
# Compile the code in app/core/ for this computer (macOS or Linux), run its
# unit tests and check that they cover all of it.
# Each test_*.cpp under tests/ is its own program.
set -eu
app=$(cd "$(dirname "$0")" && pwd)
. "$app/scripts/sdk.sh"
. "$app/scripts/compiler.sh"
unity="$MCUXSDK/components/unity"
cjson="$MCUXSDK/middleware/cjson"
out="$app/build/tests"
rm -rf "$out"
mkdir -p "$out"
cd "$app"
# None of our file names has a space, so these lists can be split.
core=$(find app/core -name "*.cpp")
tests=$(find tests -name "test_*.cpp")

# These come with the SDK, so their warnings are not ours to fix.
cc -std=c99 -w -c "$unity/unity.c" -o "$out/unity.o"
cc -std=c99 -w -DCJSON_NESTING_LIMIT=8 -c "$cjson/cJSON.c" -o "$out/cJSON.o"

# Each test writes its results to a file, so they can all run at once.
run_test() {
    $cxx $warnings -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -fprofile-instr-generate -fcoverage-mapping -Iapp -Itests -isystem "$unity" -isystem "$cjson" \
        $core "$1" "$out/unity.o" "$out/cJSON.o" -o "$out/$2" &&
        LLVM_PROFILE_FILE="$out/$2.profraw" "$out/$2" && touch "$out/$2.passed"
}

# The pretend board that payload-monitor-ui uses.
run_simulator_tests() {
    $cxx $warnings -g -fsanitize=address,undefined -fno-sanitize-recover=all \
        -Iapp -isystem "$cjson" $core simulator/simulated_board.cpp "$out/cJSON.o" \
        -o "$out/simulated_board" &&
        SIMULATOR="$out/simulated_board" python3 -B tests/simulator/test_simulate.py &&
        touch "$out/simulator.passed"
}
run_simulator_tests >"$out/simulator.log" 2>&1 &

python3 -B tests/docs/test_requirements.py >"$out/requirements.log" 2>&1 && touch "$out/requirements.passed" &

python3 -B tests/scripts/test_install_image.py >"$out/install_image.log" 2>&1 && touch "$out/install_image.passed" &

# The board's HTTPS code, with the SDK's Mbed TLS, talking to servers on this computer.
run_https_tests() {
    mbedtls="$MCUXSDK/middleware/mbedtls3x"
    set -- -DMBEDTLS_CONFIG_FILE='"tls_config.h"' "-I$app/tests/support/mac" "-I$app/config" -isystem "$mbedtls/include"
    mkdir -p "$out/mbedtls"
    (cd "$out/mbedtls" && printf '%s\0' "$mbedtls"/library/*.c | xargs -0 -P 8 -n 8 cc -O1 -w "$@" -c) &&
        $cxx $warnings -g -fsanitize=address,undefined -fno-sanitize-recover=all \
            "$@" -Iapp app/hal/network/https_server.cpp app/hal/network/tls_connection.cpp app/core/messaging/http.cpp \
            app/core/messaging/server_url.cpp app/core/sampling/format.cpp app/core/updating/version.cpp \
            tests/hal/network/post_over_https.cpp "$out"/mbedtls/*.o -o "$out/post_over_https" &&
        POST_OVER_HTTPS="$out/post_over_https" python3 -B tests/hal/network/test_https_server.py &&
        touch "$out/https.passed"
}
run_https_tests >"$out/https.log" 2>&1 &

objects=
for test in $tests; do
    name=$(basename "$test" .cpp)
    run_test "$test" "$name" >"$out/$name.log" 2>&1 &
    objects="${objects:+$objects -object }build/tests/$name"
done
wait
cat "$out"/*.log
for test in $tests simulator https requirements install_image; do
    [ -f "$out/$(basename "$test" .cpp).passed" ] || { echo "TESTS FAILED"; exit 1; }
done

${llvm}llvm-profdata merge "$out"/*.profraw -o "$out/tests.profdata"
# $objects is a list of arguments, so it must be split.
${llvm}llvm-cov report $objects -instr-profile="$out/tests.profdata" $core | tee "$out/coverage.txt"
# The total line has four groups: how many, how many missed, and the percentage.
awk '$1 == "TOTAL" && $3 + $6 + $9 + $12 == 0 { covered = 1 }
    END { if (!covered) { print "NOT FULLY COVERED"; exit 1 } }' "$out/coverage.txt"
