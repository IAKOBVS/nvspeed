# F12 - STEPDOWN guard inspects curve[0] instead of the curve minimum

- **Finding**: the startup guard compares `STEPDOWN_MAX` with
  `nv_temptospeed[0]`, assuming the curve is monotonic and index 0 is its
  minimum. A low-idle curve that is 0 below 50 C and 33 above it is rejected
  even though the lowest speed ever commanded is the hardware minimum (33),
  so `nv_step()` cannot underflow.
- **Location**: `nvspeed.c` (`nv_init`, STEPDOWN guard).
- **Expected**: the guard uses the effective minimum fan speed (curve minimum
  clamped by the hardware minimum); the daemon starts.
- **Actual**: the daemon exits with "STEPDOWN_MAX (4) is greater than the
  minimum fan speed (0)".
- **Severity**: low (valid custom curves cannot be used).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f12-stepdown-curve-min/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f12-stepdown-curve-min
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f12-stepdown-curve-min
```

The fake NVML reports a hardware fan range of 33..100; the repro curve is 0
for 0-49 C and 33 for 50 C and above.

## Observed output (before the fix)

```text
F12 STEPDOWN curve-minimum repro
curve[0]=0 curve min=0 hardware min=33 STEPDOWN_MAX=4
child exit status: 1
expected after fix: 0
child stderr: STEPDOWN_MAX (4) is greater than the minimum fan speed (0).
.../nvspeed.c:505:nv_init
nvspeed: Success
```

After the fix the child exits `0` and prints no stderr.

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
