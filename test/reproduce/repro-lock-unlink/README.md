# Lock-unlink race (`nv_mode_cleanup` unlinking a held lock file)

- **Finding**: if the single-instance lock file is unlinked while an instance
  still holds it, a second instance can lock the orphaned inode while a third
  creates and locks a fresh inode at the same path - two daemons run. The
  TLA+ model witnesses exactly this with `BuggyUnlink = TRUE`
  (`proofs/tla/NvRampLock.tla:65-69`, invariant `MutualExclusion` at
  `:96-97`, `NvRampLockBuggy.cfg`).
- **Location**: `nvspeed.c:289-294` (`nv_mode_cleanup`, lock file handling)
  and `nvspeed.c:957-969` (`nv_mode_setup`, open + `flock`).

## Status: already fixed in the current tree (round 13)

This round's task said the tree may already contain a fix, and it does.
`nv_mode_cleanup()` no longer unlinks the lock file:

```c
/* nvspeed.c:286-296 */
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	/* Keep the lock file: removing it would let two instances lock different
	 * inodes. flock is released by closing the descriptor (or process exit). */
	if (nv_fd_lock >= 0) {
		(void)close(nv_fd_lock);
		nv_fd_lock = -1;
	}
	(void)rmdir(NVSPEED_PATH);
```

and `nv_mode_setup()` still opens and flocks that path with
`O_CREAT | O_RDWR | O_CLOEXEC` (`nvspeed.c:958-969`). `CHANGES.md:33-36`
records the fix. The defect is therefore **not reproducible against the
current tree**; this repro checks the fixed property and replays the old
sequence to show the race is real.

## Expected vs actual

- **Expected (current code)**: cleanup closes the lock descriptor without
  unlinking; the path keeps naming the locked inode, so a later instance is
  refused while another holds it.
- **Actual (current code)**: as expected - see the output below.
- **Old behavior (buggy)**: after unlink-while-held, two instances hold
  `flock` on different inodes (raw-syscall replay prints `1`).

## Command

```sh
/home/james/.local/src/iakobvs-workspace/nvspeed/test/reproduce/repro-lock-unlink/run.sh
```

`run.sh` compiles `repro.c` (which includes the real `nvspeed.c` through
`test/include/nvspeed_fixture.h`, using a `/tmp/opencode` runtime directory)
and runs it. Override the build/temp dirs with `NVSPEED_REPRO_BUILD` /
`NVSPEED_REPRO_TMP`.

## Observed output

```text
lock-unlink race repro
B blocked while A holds lock:           1 (expected 1)
B locks after cleanup closes A:         1 (expected 1)
C blocked while B holds the same inode: 1 (expected 1)
lock path inode unchanged by cleanup:   1 (expected 1)
old unlink-while-held sequence lets two instances lock: 1 (expected 1, the bug)
PASS: current cleanup keeps one lock inode
```

Exit status `0`. The last line is deliberate: it is the raw open/flock/
unlink/close replay of the old cleanup, showing the split-inode race that the
current cleanup avoids.

## Reproducibility

Always. Deterministic: no timing race, GPU, or root is involved. The
fixed-property checks use real `flock` semantics on one path; the old-sequence
line uses plain syscalls on a scratch file.

## Root cause (of the original defect)

`flock` locks are attached to the open file description, not the path. If the
cleanup path unlinks the file before closing it, an instance that already
opened the old inode can acquire the lock on it after the holder exits, while
a new instance creates a new inode at the same path and locks that one too.
Keeping the lock file (and letting close/exit release the lock) preserves the
path-to-inode identity that makes the advisory lock a single-instance
guarantee. The fix that landed is exactly that; no further fix is proposed.
