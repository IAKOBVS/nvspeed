# F15 - The return value of nanosleep() is ignored

- **Finding**: `nv_mainloop()` called `nanosleep(&nv_ts, NULL)` without
  checking the result. An invalid `INTERVAL` (e.g. `tv_nsec >= 1e9`) makes it
  fail with `EINVAL` immediately, turning the control loop into a busy loop
  at 100% CPU.
- **Location**: `nvspeed.c` (`nv_mainloop`, end of the loop body).
- **Expected**: `EINTR` resumes the remaining time; an invalid interval is
  repaired (logged, fall back to 1 s) instead of spinning.
- **Actual**: the error is discarded and the invalid interval is retried
  forever.
- **Severity**: low.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f15-nanosleep-einval/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f15-nanosleep-einval
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f15-nanosleep-einval
```

The fixture's `nanosleep` shim returns `EINVAL` for an invalid timespec, like
the real syscall. `nv_ts` starts at `0.1000000000` (invalid) and the loop runs
two iterations; a valid interval returns immediately instead of sleeping.

## Observed output (before the fix)

```text
F15 nanosleep-EINVAL repro
interval before: 0.1000000000
nanosleep calls: 2
last requested: 0.1000000000
interval after: 0.1000000000
expected after fix: 0 <= nsec < 1000000000
```

After the fix:

```text
nvspeed: nanosleep: Invalid argument; falling back to 1s.
F15 nanosleep-EINVAL repro
interval before: 0.1000000000
nanosleep calls: 2
last requested: 1.000000000
interval after: 1.000000000
expected after fix: 0 <= nsec < 1000000000
```

## Reproducibility

Always. Deterministic; the shim does not really sleep for valid intervals in
this repro.
