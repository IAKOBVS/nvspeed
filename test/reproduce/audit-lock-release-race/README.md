# AUDIT - Single-instance lock is released before NVML teardown

- **Finding**: `nv_cleanup()` calls `nv_mode_cleanup()` first, which unlinks
  the lock path and closes the lock fd, and only afterwards restores the
  automatic fan policy and calls `nvmlShutdown()`. A second `nvspeed` started
  in that window creates a new lock inode, acquires it, and initializes NVML
  while the first instance is still shutting NVML down and resetting fan
  policy to automatic - the reset can undo the new instance's fan settings.
- **Introducing commit**: `eb52f1b` (2026-07-05, "config: improve") moved
  `nv_mode_cleanup()` from the end of `nv_cleanup()` to the beginning. The
  uncommitted F1 fix (flock + close of the lock fd inside `nv_mode_cleanup`)
  keeps the same ordering.
- **Location**: `nvspeed.c:308-338` (`nv_cleanup`, `nv_mode_cleanup()` at
  line 320), `nvspeed.c:275-287` (`nv_mode_cleanup`), `nvspeed.c:864-903`
  (`nv_mode_setup`).
- **Expected**: while the first instance is still tearing down NVML and
  restoring fan policy, a second instance is refused ("another instance is
  already running") and can only start after cleanup finishes.
- **Actual**: the second instance's `nv_mode_setup()` succeeds while the first
  is blocked inside `nvmlShutdown()`.
- **Severity**: medium (small window at exit/reload, but it defeats the
  single-instance guarantee exactly when hardware state is being reset).

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
mkdir -p /tmp/opencode/nvspeed-repro-build /tmp/opencode/nvspeed-repro-tmp
gcc -std=gnu11 -g -O0 -Wall -Wextra -Wno-unused-function -Wno-unused-variable \
    -I. -Ilib/binaryfs -DNVSPEED_TEST_TMPDIR='"/tmp/opencode/nvspeed-repro-tmp"' \
    test/reproduce/audit-lock-release-race/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/audit-lock-release-race
ulimit -c 0
/tmp/opencode/nvspeed-repro-build/audit-lock-release-race
```

`fake_nvml_block.h` is a copy of `test/include/fake_nvml.h` whose
`nvmlShutdown()` announces entry and blocks until released. The repro forks a
first instance that takes the real lock (`nv_mode_setup`) and runs the real
`nv_cleanup()`; once it is blocked in shutdown, a second process runs the real
`nv_mode_setup()`.

## Observed output

Before the fix:

```text
AUDIT lock-release-before-shutdown repro
first instance: blocked inside nvmlShutdown (lock path unlinked)
second instance nv_mode_setup: SUCCEEDED while the first is still shutting down (exit 0)
expected: the second instance is refused until the first finished cleanup
```

After the fix:

```text
AUDIT lock-release-before-shutdown repro
first instance: blocked inside nvmlShutdown (lock path still present)
second instance nv_mode_setup: refused (correct) (exit 1)
expected: the second instance is refused until the first finished cleanup
```

## Reproducibility

Always. The blocking shutdown hook makes the ordering deterministic; no
timing race is needed.

## Suggested fix direction

Release the runtime files/lock after the NVML teardown and fan-policy restore
(or split `nv_mode_cleanup()` so the lock unlink+close is the last step of
`nv_cleanup()`). No code is changed here (audit only).
