#!/bin/sh
# Send made-up readings to a server: ./server/run_simulator.sh [address]
set -eu
app=$(cd "$(dirname "$0")/.." && pwd)
. "$app/scripts/sdk.sh"
. "$app/scripts/mac.sh"
cjson="$MCUXSDK/middleware/cjson"
mkdir -p "$app/build/simulator"
cc -std=c99 -w -DCJSON_NESTING_LIMIT=8 -c "$cjson/cJSON.c" -o "$app/build/simulator/cJSON.o"
$cxx -I"$app/app" -I"$cjson" $(find "$app/app/core" -name "*.cpp") "$app/server/simulated_board.cpp" \
    "$app/build/simulator/cJSON.o" -o "$app/build/simulator/simulated_board"
set -a
. "$app/server/keys.env"
set +a
exec python3 "$app/server/simulate.py" "$app/build/simulator/simulated_board" "${1:-http://127.0.0.1:8080}"
