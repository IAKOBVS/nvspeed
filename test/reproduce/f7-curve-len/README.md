# F7 - Curve tables are indexed using the medium table's length

- **Finding**: `NVSPEED_CURVE_LEN` is `LEN(nv_table_temptospeed_med)`
  (`nvspeed.c:108`), but the same macro clamps and bounds the index for
  whatever table `nv_temptospeed` points at (`nvspeed.c:769-770`), and
  `nvspeed-print.c` uses `table_len = sizeof(nv_table_temptospeed_med)` for
  the high/default tables too (`nvspeed-print.c:22,76,85`). Nothing checks
  that the tables have the same length, so a shorter high or default table
  in `config.h` is read out of bounds and a longer one is silently
  truncated.
- **Location**: `nvspeed.c:106-108`, `:745-770`; `nvspeed-print.c:22`,
  `:76`, `:85`; the tables in `config.def.h:39`, `:164`.
- **Expected**: a build-time error when any curve table's length differs
  from the medium table's.
- **Actual**: the mismatch compiles; the short table is indexed with the
  medium length.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build
gcc -std=gnu11 -g -O0 -Wall -Wextra -fsanitize=address -I. \
    test/reproduce/f7-curve-len/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f7-curve-len
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f7-curve-len
```

The repro includes the real `config.h` and applies the same
`NVSPEED_CURVE_LEN` macro to a table one entry shorter than the medium
table - what a mismatched `config.h` entry produces.

## Observed output (before the fix)

```text
F7 curve-length repro
medium table length (NVSPEED_CURVE_LEN): 120
short table length: 119
index used for temp 119: 119
==ERROR: AddressSanitizer: global-buffer-overflow
0x... is located 0 bytes after global variable 'nv_table_temptospeed_short' ... of size 119
SUMMARY: AddressSanitizer: global-buffer-overflow test/reproduce/f7-curve-len/repro.c:35 in main
```

- **Expected**: the mismatch is rejected at compile time.
- **Actual**: the build succeeds and the read is one byte past the table.

## Fix

`nvspeed.c` and `nvspeed-print.c` declare negative-length arrays unless the
high and default tables match the medium table, so a mismatched `config.h`
fails to compile with the check's name in the diagnostic.
