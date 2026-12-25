#!/bin/sh
# Start the server on this computer. The first run makes two random keys and
# keeps them in server/keys.env, which git ignores.
set -eu
cd "$(dirname "$0")"
if [ ! -f keys.env ]; then
    (
        umask 077
        echo "PAYLOAD_MONITOR_DEVICE_KEY=$(openssl rand -hex 32)" >keys.new
        echo "PAYLOAD_MONITOR_ADMIN_KEY=$(openssl rand -hex 32)" >>keys.new
        mv keys.new keys.env
    )
    echo "Made new keys in server/keys.env"
fi
set -a
. ./keys.env
set +a
exec python3 payload_monitor_server.py
