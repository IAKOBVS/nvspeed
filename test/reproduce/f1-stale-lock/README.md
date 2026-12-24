# F1 - Stale `O_EXCL` lock blocks every later start

- **Finding**: The single-instance lock is a bare `O_CREAT|O_EXCL` file with no
  PID or liveness check. If the daemon dies without running its cleanup
  (SIGKILL, SIGQUIT, or a signal before handlers are installed), every later
  start reports "another instance is already running" until the file is
  removed by hand.
- **Location**: `nvspeed.c:853-856` (lock create + message),
  `nvspeed.c:275-279` (lock is only unlinked from cleanup),
  `nvspeed.c:400-409` (only TERM/INT/HUP are handled; `nv_sig_setup` runs in
  `nv_init` at `nvspeed.c:434`, after `nv_mode_setup` at `main`, `nvspeed.c:938`).
- **Expected**: After the previous instance is gone, a new start either takes
  over the lock or reports the actual state; the lock encodes who owns it.
- **Actual**: The empty lock file left by a SIGKILLed process makes the next
  start exit 1 with "another instance is already running". Only deleting the
  file unblocks startup.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -I test/include -Ilib/binaryfs \
    -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' -DENABLE_ASSERTS \
    test/reproduce/f1-stale-lock/repro.c -o /tmp/opencode/nvspeed-repro-build/f1-stale-lock
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/f1-stale-lock
```

The fixture redirects `NVSPEED_PATH` to
`/tmp/opencode/nvspeed-repro-tmp/nvspeed-it` (`test/include/nvspeed_fixture.h:31-32`),
so the real `/tmp/nvspeed` is not touched.

## Observed output

```text
F1 stale lock repro
holder child terminated by signal: 9 (SIGKILL=9)
lock file after kill: exists=1 size=0
next start: exit=1
next start stderr: nvspeed: another instance is already running.
start after removing the stale lock: exit=0
```

- Second start: **exit 1**, stderr `nvspeed: another instance is already running.`
- Lock file: **size 0** (no PID, no owner information at all).
- Third start after `nv_mode_cleanup()`: **exit 0**.

## Root cause

`nv_mode_setup()` (`nvspeed.c:853`) treats `open(..., O_CREAT|O_EXCL)` failing
with `EEXIST` as proof that a live instance exists and calls
`exit(EXIT_FAILURE)`. Nothing records the owner's PID, and there is no `flock`
or `/proc` liveness probe, so a leftover file is indistinguishable from a
running daemon. The file is only removed by `nv_mode_cleanup()`
(`nvspeed.c:275-279`), which requires a graceful path. SIGKILL and SIGQUIT
(SIGQUIT is not handled at all, `nvspeed.c:400-409`) skip it, and even SIGTERM's
handler is installed only later in `nv_init`, so a TERM in the window between
lock creation and handler installation also leaves the lock behind (race).

## Reproducibility

Always. Deterministic: SIGKILL never runs the cleanup, and the child reports
its exit status through `waitpid`. (SIGQUIT behaves the same; it was not run
separately.)

## Suggested fix direction

Write the PID into the lock and, on `EEXIST`, check whether that PID is alive
(and is nvspeed); or use `flock`/`F_SETLK` so the kernel releases the lock when
the process dies. Install signal handlers before creating the lock and handle
SIGQUIT. No code is proposed here.
