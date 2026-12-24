# F9 - IPC temperature-write failures terminate the daemon

- **Finding**: `nv_temp_write()` and `nv_temp_bfs_write()` call
  `DIE_GRACEFUL` when a `pwrite`, `ftruncate`, or `bfs_write` fails
  (`nvspeed.c:628-641`, `:675-678` before the fix), even though the readers
  (`cfan`, `dwmblocks-fast`) use `bfs_read_weak*` and tolerate a missing or
  stale writer. A full or read-only tmpfs therefore kills fan control.
- **Location**: `nv_temp_write()` (legacy text backend),
  `nv_temp_bfs_write()` (binaryfs backend), and their call sites in
  `nv_mainloop()`.
- **Expected**: the failure is logged and the daemon keeps regulating fans;
  the next loop retries.
- **Actual**: the process exits with `EXIT_FAILURE` through
  `DIE_GRACEFUL`.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f9-ipc-write-nonfatal/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/f9-ipc-write-nonfatal
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f9-ipc-write-nonfatal
```

The repro builds with the legacy text backend and forces `pwrite()` to
return 0 in a forked child that calls the real `nv_temp_write()`.

## Observed output (before the fix)

```text
F9 IPC write-failure repro
child exit status: 1
child stderr: test/include/../../nvspeed.c:667:nv_temp_write
nvspeed: fake nvml error
```

- **Expected**: the child reports the error and exits 0.
- **Actual**: `DIE_GRACEFUL` makes the child exit 1.

## Fix

Both writers log the error with `strerror(errno)` and return -1; the
mainloop keeps running (the legacy path retries when the write failed, and
`bfs_write` retries on the next call by contract). The tests that encoded the
fatal contract now expect `EXIT_SUCCESS` plus the diagnostic.
