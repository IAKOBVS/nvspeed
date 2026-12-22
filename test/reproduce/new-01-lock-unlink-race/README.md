# NEW-01 - Unlinking the lock file lets two instances hold the flock

- **Finding**: `nv_mode_cleanup()` unlinks the lock file before closing it.
  Instance B can open inode X while A still holds it; A unlinks X and closes;
  B locks X; C creates a new inode Y and locks that. B and C both run.
- **Location**: `nvspeed.c` (`nv_mode_cleanup`, lock unlink; `nv_mode_setup`,
  flock).
- **Expected**: the lock path always names the inode every instance locks, so
  only one process can hold it.
- **Actual**: after the cleanup unlink, two processes hold the lock on
  different inodes.

## Command

```sh
cd /home/james/.local/src/iakobvs-workspace/nvspeed
gcc -std=gnu11 -g -O0 -Wall -Wextra \
    test/reproduce/new-01-lock-unlink-race/repro.c \
    -o /tmp/opencode/nvspeed-repro-build/new-01-lock-unlink-race
/tmp/opencode/nvspeed-repro-build/new-01-lock-unlink-race
```

The repro performs the exact open/flock/unlink/close sequence with raw
syscalls, once with the cleanup unlink and once without it (the fixed
behavior).

## Observed output (before the fix)

```text
NEW-01 lock unlink race repro
with cleanup unlink (current): both instances locked: 1 (expected 1)
without unlink (fixed):       both instances locked: 0 (expected 0)
```

After the fix `nv_mode_cleanup()` no longer unlinks the lock file, so the
first line's scenario no longer exists; the second line shows the fixed
behavior.

## Reproducibility

Always. Deterministic; no timing race is needed.
