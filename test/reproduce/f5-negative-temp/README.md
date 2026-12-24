# F5 - Negative NVML temperature becomes `UINT_MAX`

- **Finding**: A negative temperature returned by NVML is converted to
  `unsigned int`, so it becomes `UINT_MAX`. The main loop then clamps to the
  hottest curve entry, commands maximum fan speed, and publishes the bogus
  value through binaryfs.
- **Location**: `nvspeed.c:79-81` (V-API result cast: `*temp = (unsigned int)tmp.temperature;`),
  `nvspeed.c:736` (`temp` is `unsigned int`), `nvspeed.c:740-747`
  (max tracking and clamp to `NVSPEED_CURVE_LEN - 1`), `nvspeed.c:763-765`
  (publish of `max`).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f5-negative-temp/repro.c -o /tmp/opencode/nvspeed-repro-build/f5-negative-temp
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f5-negative-temp
```

The fake NVML (`test/include/fake_nvml.h`) reports `-1` C, which is what a
driver writing `-1` into an `unsigned int *temp` produces.

## Observed output

```text
F5 negative temperature repro
NVML temperature reported (as int): -1
curve length: 120
curve value at the hottest entry [119]: 100
fan speed commands issued: 1
fan speed applied: 100
published temp.bfs value: 4294967295
```

- **Expected**: A negative reading is rejected (NVML error) or treated as
  unavailable/0; no fan command is derived from it and no bogus temperature is
  published.
- **Actual**: 100% fan speed is applied and `temp.bfs` holds
  **4294967295** (`(int64_t)UINT_MAX`), which readers such as `cfan` and
  `dwmblocks-fast` will interpret as a gigantic temperature.

## Additional impact (legacy text backend, analysis only)

With `NVSPEED_PRINT_TEMP 1`, `nv_temp_write()` receives the same `UINT_MAX`.
`NVSPEED_ASSERT(temp <= 999)` (`nvspeed.c:619`) aborts debug builds, and
without asserts `c_utoa_lt3_p()` (`nvspeed.c:533-554`) writes ten digits into a
3-byte slot of the 8-byte `buf` (`nvspeed.c:620-626`) - a stack overflow. This
facet was not executed; it follows from the code path.

## Root cause

The V-API wrapper stores the signed `nvmlTemperature_t.temperature` into an
`unsigned int` out-parameter without a range check, and `nv_mainloop` never
validates `temp` before using it as a curve index and as the published value.
The clamp at `nvspeed.c:745` turns an out-of-range value into "hottest",
which is the dangerous direction for fan control.

## Reproducibility

Always for the binaryfs backend when NVML yields a negative value (the fake
reports it deterministically). The legacy abort/overflow is deterministic too
but was not run (harness-limited: the default config builds the binaryfs
backend only).

## Suggested fix direction

Treat the temperature as signed (or reject values above a sane maximum) right
after the NVML call, fail/skip the sample instead of clamping to the hottest
entry, and never publish an out-of-range value. No code is proposed here.
