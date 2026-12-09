#!/usr/bin/env bash

# copies the work folders of the tests that failed in the last CTest run (screenshots, logs, the files of their plot runs) into a
# folder for upload, without files over 20 MB
# usage: collect-failed-tests.sh <build directory> <target folder>

set -euo pipefail

build=$1
target=$2
mkdir -p "${target}"
failed="${build}/Testing/Temporary/LastTestsFailed.log"
[[ -f "${failed}" ]] || exit 0
sed -n 's/^[0-9]*://p' "${failed}" | while read -r name; do
    if [[ -d "${build}/tests/work/${name}" ]]; then
        cp -r "${build}/tests/work/${name}" "${target}/"
    fi
done
find "${target}" -type f -size +20M -delete
