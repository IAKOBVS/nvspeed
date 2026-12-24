# F4 - Commanded fan speed ignores the hardware min/max range

- **Finding**: `nv_init()` queries `nvmlDeviceGetMinMaxFanSpeed()` but only
  prints the values in debug builds, and `nv_mainloop()` passes the raw curve
  value to `nvmlDeviceSetFanSpeed_v2()`.
- **Introducing commit**: `af87fe4` (2026-01-24, "update") added the min/max
  query without using the result.
- **Location**: `nvspeed.c:453-458` (`nv_init`), `nvspeed.c:745-761`
  (`nv_mainloop`).
- **Expected**: the commanded speed stays within the fan's hardware range.
- **Actual**: the raw curve value (here 95) is commanded although the fan's
  maximum is 50.
- **Severity**: medium (out-of-range commands are rejected or misapplied by
  the driver; the daemon then believes the speed was applied).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f4-hw-fan-range/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f4-hw-fan-range
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f4-hw-fan-range
```

The fake NVML reports a fan range of 33..50 and a temperature of 80 C, whose
medium-curve entry is 95.

## Observed output (before the fix)

```text
F4 hardware fan range repro
curve value at 80 C: 95
hardware range: 33..50
fan speed applied: 95
expected: 50 (clamped to the hardware maximum)
```

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
