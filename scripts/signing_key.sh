#!/bin/sh
# Make the key that signs our firmware. Do this once, ever: boards accept only firmware
# signed with the key whose public half was in their bootloader. Back the file up, and
# never commit or share it.
set -eu
app=$(cd "$(dirname "$0")/.." && pwd)
. "$app/scripts/tools.sh"
[ ! -e "$SIGNING_KEY" ] || { echo "$SIGNING_KEY already exists" >&2; exit 1; }
umask 077
mkdir -p "$(dirname "$SIGNING_KEY")"
imgtool keygen -k "$SIGNING_KEY" -t ecdsa-p256
imgtool getpub -k "$SIGNING_KEY" >"$app/bootloader/public_key.c"
echo "Back up $SIGNING_KEY and commit bootloader/public_key.c"
