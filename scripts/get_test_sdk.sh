#!/bin/sh
# Fetch the few SDK files that test.sh needs, at the commits in SDK v26.12.00:
#     scripts/get_test_sdk.sh folder && MCUXSDK=folder ./test.sh
# For computers without the whole SDK. When the SDK is upgraded, take the new
# commits from its manifests, or with "git rev-parse HEAD" in each folder.
set -eu
sdk=$1

# The folder in the SDK, where it comes from, the commit, and the files wanted.
fetch() {
    folder="$sdk/$1" url=$2 commit=$3
    shift 3
    git init -q "$folder"
    git -C "$folder" config remote.origin.url "$url"
    git -C "$folder" sparse-checkout set --no-cone "$@"
    git -C "$folder" fetch -q --depth 1 --filter=blob:none origin "$commit"
    git -C "$folder" checkout -q FETCH_HEAD
}

fetch components https://github.com/nxp-mcuxpresso/mcux-component 049347b51e48ea339a758a1eadd9658f2fb154f1 /unity/
fetch middleware/cjson https://github.com/nxp-mcuxpresso/cJSON 0eea3821bbbbac4071c029f8dfd53aa5267b69c3 '/cJSON.*'
fetch middleware/mbedtls3x https://github.com/NXP/nxp_mbedtls 888522a34dfb8f8b7d02bd18fec5a9c4dd5cd1cc /library/ /include/
