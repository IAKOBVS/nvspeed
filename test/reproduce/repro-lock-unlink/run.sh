#!/bin/sh
# Build and run the lock-unlink repro against the current nvspeed tree.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo=$(CDPATH= cd -- "$here/../../.." && pwd)
build=${NVSPEED_REPRO_BUILD:-/tmp/opencode/nvspeed-repro-build}
tmp=${NVSPEED_REPRO_TMP:-/tmp/opencode/nvspeed-repro-tmp}
mkdir -p "$build" "$tmp"
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I"$repo" -I"$repo/test/include" -I"$repo/lib" \
    -DNVSPEED_TEST_TMPDIR="\"$tmp\"" -DENABLE_ASSERTS \
    "$here/repro.c" \
    -o "$build/repro-lock-unlink"
ulimit -c 0
exec "$build/repro-lock-unlink"
