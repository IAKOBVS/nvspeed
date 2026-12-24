# F6 - Custom `FAN_CURVE_DEFAULT` writes no curve file, then dies on `chmod`

- **Finding**: `nv_mode_setup()` only writes the curve file when the active
  table is pointer-identical to the medium or high table, but then
  unconditionally `chmod()`s the curve file. With a user-defined
  `FAN_CURVE_DEFAULT` and no `--medium`/`--high`, no file is written and
  startup aborts. In assert-enabled builds the assertion in `main` fires first.
- **Location**: `nvspeed.c:103` (default comes from `FAN_CURVE_DEFAULT`),
  `nvspeed.c:857-867` (curve written only for the medium/high tables),
  `nvspeed.c:868-871` (unconditional chmod + `nv_exit`), `nvspeed.c:937`
  (assert that the curve is medium or high).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f6-custom-default-curve/repro.c -o /tmp/opencode/nvspeed-repro-build/f6-custom-default-curve
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f6-custom-default-curve
```

`config.h` is not modified: a user table (neither medium nor high) is assigned
to `nv_temptospeed`, exactly what `FAN_CURVE_DEFAULT` being custom produces at
`nvspeed.c:103`.

## Observed output

```text
F6 custom FAN_CURVE_DEFAULT repro
custom table is medium: 0, is high: 0
nv_mode_setup() child: exit=1
nv_mode_setup() child stderr:
nvspeed: can't chmod /tmp/opencode/nvspeed-repro-tmp/nvspeed-it/curve.
nvspeed: No such file or directory
nvspeed: Success
curve file left behind: 0
main() child: exit=134 (killed by signal)
main() child stderr:
f6-custom-default-curve: test/include/../../nvspeed.c:937: spec_main_nvspeed_f6_custom_default_curve: Assertion `nv_temptospeed == nv_table_temptospeed_med || nv_temptospeed == nv_table_temptospeed_high' failed.
```

- **Expected**: Startup succeeds with the configured custom curve (the curve
  metadata is either written from the active table or not required).
- **Actual**: `nv_mode_setup()` **exit 1** after chmod `ENOENT` (plus the
  misleading `nvspeed: Success` from `nv_exit(NVML_SUCCESS)`); with
  `ENABLE_ASSERTS`, `main` **aborts with SIGABRT (exit 134)** at
  `nvspeed.c:937` before reaching it.

## Root cause

The curve file name is written only for the two built-in tables by pointer
identity (`nvspeed.c:857,862`), while the permission fix-up
(`nvspeed.c:868`) assumes the file always exists. `FAN_CURVE_DEFAULT` is
allowed to be any table, so a custom default skips both writes and then hits
`chmod` on a nonexistent path; `nv_exit` is called with `NVML_SUCCESS`, which
also prints `nvspeed: Success`. The debug assertion encodes the same
medium/high assumption and aborts earlier.

## Reproducibility

Always. Deterministic for any build whose `FAN_CURVE_DEFAULT` is neither
`nv_table_temptospeed_med` nor `nv_table_temptospeed_high` and that is started
without `--medium`/`--high`.

## Suggested fix direction

Decouple the curve metadata from pointer identity: name the active curve (or
skip the file entirely) for an arbitrary default, and only `chmod` a file that
was actually created. Relax or remove the medium/high-only assertion. No code
is proposed here.
