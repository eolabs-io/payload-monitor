#!/bin/sh
# Send made-up readings to a server: ./server/run_simulator.sh [address]
set -eu
app=$(cd "$(dirname "$0")/.." && pwd)
. "$app/sdk.sh"
cjson="$MCUXSDK/middleware/cjson"
mkdir -p "$app/build-simulator"
cc -std=c99 -w -DCJSON_NESTING_LIMIT=8 -I"$app/src" -I"$cjson" "$app"/src/control.c "$app"/src/format.c \
    "$app"/src/ntp.c "$app"/src/sample_queue.c "$app"/src/upload.c "$cjson/cJSON.c" \
    "$app/server/simulated_board.c" -o "$app/build-simulator/simulated_board"
set -a
. "$app/server/keys.env"
set +a
exec python3 "$app/server/simulate.py" "$app/build-simulator/simulated_board" "${1:-http://127.0.0.1:8080}"
