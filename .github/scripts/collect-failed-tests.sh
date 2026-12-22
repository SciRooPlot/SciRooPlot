#!/usr/bin/env bash

# packs the work folders of the tests that failed in the last CTest run (screenshots, logs, the files of their plot runs) into a
# folder for upload, one archive per test, without files over 20 MB (packed: a work folder may hold file names that an upload refuses,
# as one with a colon)
# usage: collect-failed-tests.sh <build directory> <target folder>

set -euo pipefail

build=$1
target=$2
mkdir -p "${target}"
failed="${build}/Testing/Temporary/LastTestsFailed.log"
[[ -f "${failed}" ]] || exit 0
sed -n 's/^[0-9]*://p' "${failed}" | while read -r name; do
    if [[ -d "${build}/tests/work/${name}" ]]; then
        (cd "${build}/tests/work" && find "${name}" \( ! -type d -o -empty \) ! -size +20M -print0) | tar czf "${target}/${name}.tar.gz" -C "${build}/tests/work" --null --no-recursion -T -
    fi
done
