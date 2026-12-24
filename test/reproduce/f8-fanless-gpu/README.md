# F8 - Startup is fatal when a GPU lacks fan control

- **Finding**: `nv_init()` treats every non-success NVML return from
  `nvmlDeviceGetMinMaxFanSpeed()`, `nvmlDeviceGetFanSpeed()` and
  `nvmlDeviceGetNumFans()` as fatal, but fanless/laptop GPUs report
  `NVML_ERROR_NOT_SUPPORTED` for those queries.
- **Location**: `nvspeed.c` (`nv_init`, fan discovery loop).
- **Expected**: a GPU without fan control is skipped; the daemon still runs
  and controls the other GPUs.
- **Actual**: the daemon exits during startup.
- **Severity**: medium (the daemon cannot start at all on fanless hardware).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f8-fanless-gpu/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f8-fanless-gpu
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f8-fanless-gpu
```

The fake NVML reports two devices; device 1 returns
`NVML_ERROR_NOT_SUPPORTED` for the fan queries, like a fanless GPU.

## Observed output (before the fix)

```text
F8 fanless-GPU startup repro
device 0: fan control, device 1: fanless (NVML_ERROR_NOT_SUPPORTED)
child exit status: 1
expected after fix: 0
child stderr: .../nvspeed.c:492:nv_init
nvspeed: fake nvml error
```

After the fix the child exits `0` and prints no stderr.

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
