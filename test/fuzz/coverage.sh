#!/bin/sh
# gcov line/branch coverage of the fuzz target:
#   before = seed corpus only (plain driver)
#   after  = after a bounded libFuzzer campaign
# usage: test/fuzz/coverage.sh [seconds]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
CC=${CC:-clang}
DURATION=${1:-60}
BASE=${OUT:-"$ROOT/.fuzz"}
TMP=${NVSPEED_TEST_TMPDIR:-"/tmp/nvspeed-fuzz-$(id -u)"}
CFLAGS="-g -O1 --coverage -I$ROOT -I$ROOT/test/include -DENABLE_ASSERTS -DNVSPEED_TEST_TMPDIR=\"$TMP\""
FILTERS="--filter nvspeed[.]c\$ --filter nvspeed-print[.]c\$ --filter fuzz_pure[.]c\$"

report() {
	# Run from the repo root (source paths in the gcno files are relative to
	# it) and pass the coverage dir as the only search path, so gcovr sees
	# only this build's gcda files, not .test/ objects from build.py runs.
	# clang emits gcov-format notes newer than GCC's gcov understands, so
	# use LLVM's gcov implementation.
	# shellcheck disable=SC2086
	( cd "$ROOT" && gcovr --root "$ROOT" --txt --txt-metric branch \
		--print-summary --gcov-executable "llvm-cov gcov" $FILTERS "$1" )
}

rm -rf "$BASE/cov-before" "$BASE/cov-after"
mkdir -p "$BASE/cov-before" "$BASE/cov-after/corpus"
for seed in "$ROOT"/test/fuzz/corpus/*; do
	cp "$seed" "$BASE/cov-after/corpus/"
done

# before: every seed once, no coverage-guided loop
# shellcheck disable=SC2086
$CC $CFLAGS -DSEED_DRIVER "$ROOT/test/fuzz/fuzz_pure.c" -o "$BASE/cov-before/seed_pure"
"$BASE/cov-before/seed_pure" "$BASE"/cov-after/corpus/*
echo "=== before: seed corpus only ==="
report "$BASE/cov-before"

# after: bounded coverage-guided campaign starting from the same seeds
# shellcheck disable=SC2086
$CC $CFLAGS -fsanitize=fuzzer "$ROOT/test/fuzz/fuzz_pure.c" -o "$BASE/cov-after/fuzz_pure"
"$BASE/cov-after/fuzz_pure" -max_total_time="$DURATION" -artifact_prefix="$BASE/cov-after/" \
	"$BASE/cov-after/corpus" >/dev/null 2>&1
echo "=== after: $DURATION s fuzz campaign ==="
report "$BASE/cov-after"
