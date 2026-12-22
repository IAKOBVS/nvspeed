#!/bin/sh
# Build and run the nvspeed libFuzzer harness (not part of build.py).
# usage: test/fuzz/run.sh [seconds]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
CC=${CC:-clang}
DURATION=${1:-60}
OUT=${OUT:-"$ROOT/.fuzz"}
TMP=${NVSPEED_TEST_TMPDIR:-"/tmp/nvspeed-fuzz-$(id -u)"}
CFLAGS="-g -O1 -I$ROOT -I$ROOT/test/include -DENABLE_ASSERTS -DNVSPEED_TEST_TMPDIR=\"$TMP\""

mkdir -p "$OUT" "$OUT/corpus"
# shellcheck disable=SC2086
$CC $CFLAGS -fsanitize=fuzzer,address,undefined "$ROOT/test/fuzz/fuzz_pure.c" -o "$OUT/fuzz_pure"
# libFuzzer writes new units into the working corpus; keep the checked-in
# seeds in test/fuzz/corpus pristine by running from a copy.
for seed in "$ROOT"/test/fuzz/corpus/*; do
	[ -e "$OUT/corpus/$(basename "$seed")" ] || cp "$seed" "$OUT/corpus/"
done
exec "$OUT/fuzz_pure" -max_total_time="$DURATION" -artifact_prefix="$OUT/" "$OUT/corpus"
