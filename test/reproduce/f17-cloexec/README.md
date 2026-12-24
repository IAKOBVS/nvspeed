# F17 - Temp and lock descriptors are opened without O_CLOEXEC

- **Finding**: `nv_temp_init()` and `nv_mode_setup()` open the long-lived
  temperature and single-instance lock descriptors without `O_CLOEXEC`, so a
  child forked/exec'd by the daemon inherits them (and with them the lock and
  the IPC file).
- **Location**: `nvspeed.c` (`nv_temp_init`, `nv_mode_setup`).
- **Expected**: both descriptors carry `FD_CLOEXEC`.
- **Actual**: `fcntl(fd, F_GETFD) & FD_CLOEXEC` is 0 for both.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f17-cloexec/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f17-cloexec
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f17-cloexec
```

The repro builds with the legacy text backend so the temp descriptor exists,
takes the lock through `nv_mode_setup()`, then checks `FD_CLOEXEC` on both
descriptors.

## Observed output (before the fix)

```text
F17 O_CLOEXEC repro
lock fd FD_CLOEXEC: 0
temp fd FD_CLOEXEC: 0
expected after fix: both 1
```

After the fix both lines print `1`.

## Reproducibility

Always. Deterministic; no GPU or hardware involved.
