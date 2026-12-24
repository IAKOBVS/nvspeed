# F11 - Zero-GPU startup depends on calloc(0) returning non-NULL

- **Finding**: with no GPU present `nv_device_count` is 0 and `nv_init()`
  calls `calloc(0, sizeof(*nv))`. C allows that to return NULL, but the code
  treated NULL as fatal (`DIE_GRACEFUL`).
- **Location**: `nvspeed.c` (`nv_init`, device-array allocation).
- **Expected**: zero devices is a valid configuration; a NULL `calloc(0)`
  result is not an error and the daemon starts.
- **Actual**: the daemon exits with `EXIT_FAILURE`.
- **Severity**: low (only libcs whose `calloc(0)` returns NULL).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f11-zero-gpu-calloc/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f11-zero-gpu-calloc
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f11-zero-gpu-calloc
```

The fake NVML reports zero devices and the fixture's `calloc` shim returns
NULL, modelling such a libc.

## Observed output (before the fix)

```text
F11 zero-GPU calloc(0) repro
device_count=0, calloc(0) -> NULL
child exit status: 1
expected after fix: 0
child stderr: .../nvspeed.c:481:nv_init
nvspeed: Success
```

After the fix the child exits `0` and prints no stderr.

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
