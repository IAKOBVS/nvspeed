# Changelog

## 2026-12-24 12:13 WIB

### Proofs: declare CBMC builtins and `nondet_uint` in a local stub header

- **`proofs/cbmc/cprover_stubs.h`**: new header declaring `__CPROVER_assert`,
  `__CPROVER_assume` and `nondet_uint()`, so clangd/LSP no longer reports them
  as undeclared. Declarations only, so CBMC still treats them as builtins.
- **`proofs/cbmc/c_utoa_lt3_p_harness.c`** and
  **`proofs/cbmc/nv_step_harness.c`**: include `cprover_stubs.h`.

## 2026-12-24 00:20 WIB

### Tests: adapt the sequence expectations to the packed binaryfs contract

- **`binaryfs.h` (shared)**: the counter is now ONE atomic word,
  `packed = (seq32 << 32) | value32` with `seq32 = (version8 << 24) | counter24`.
  The seqlock parity protocol is gone: the version is bumped at each write
  start, the counter increments once per publish, and `seq` is meant for
  equality comparison only (heartbeat/stale detection), never ordering.
- **`test/unit/nvspeed/nv_mainloop_zero_devices`**: replaces the old
  parity/`seq == 2`/`restart << 32` asserts with the new invariants: `seq`
  advanced from its initial 0, the counter half advanced by exactly one, and
  the version half is exactly one write epoch (the counter increment does not
  carry into it). No evenness is asserted.
- **`test/unit/nvspeed/nv_mainloop_bfs_seq_heartbeat`** and
  **`test/unit/nvspeed/nv_mainloop_bfs_stale_file`**: `seq2 > seq1` becomes
  `seq2 != seq1` - a changed `seq` is the documented heartbeat signal, while
  ordering is not guaranteed.
- **`test/unit/nvspeed/nv_cleanup_side_effects`**: comment updated (no
  "monotonic" claim).

## 2026-12-23 23:07 WIB

### Tests: cover unsupported fan-speed/fan-count queries in `nv_init`

- **`test/include/fake_nvml.h`**: adds per-query `unsupported_fanspeed_mask`
  and `unsupported_numfans_mask` (default 0, so existing tests are unchanged)
  so a device can support min/max speed but not the fan-speed or fan-count
  query. The existing per-device `unsupported_mask` is preserved via a small
  `nvml_fake_mask_unsupported()` helper.
- **`test/unit/nvspeed/nv_init_unsupported_fan_queries`**: new test. Device 0
  returns `NVML_ERROR_NOT_SUPPORTED` from the fan-speed query - it is skipped
  before the fan-count query (num_fans stays 0, no fan-count call). Device 1
  returns it from the fan-count query - treated as fanless, not fatal.
- Coverage: lines 98.8% -> 99.5% (395 -> 398 of 400), branches 86.3% -> 86.9%
  (283 -> 285 of 328); nvspeed.c:535 and nvspeed.c:551 are now covered.

## 2026-12-23 22:30 WIB

### Keep the binaryfs counter across restarts

- **`nvspeed.c` `nv_mode_cleanup()`**: no longer unlinks
  `NVSPEED_FILE_TEMP_BFS`. Invariant: the counter path persists across
  restarts, so readers keep the same inode and a restarted writer continues
  the same `seq`. Readers pin the mapped inode with their fd, so unlinking
  never detached them - it only split them from later readers of a fresh file
  whose `seq` restarts. Dead writers are detected by an unchanged `seq`, not
  by the path disappearing. An empty or legacy-text file at the path is still
  recovered by the writer. The lock file keeps its existing keep-in-place
  behavior for the same identity reason.
- The legacy text temp (`NVSPEED_FILE_TEMP`) is still unlinked: it is read by
  path with no fd pinned between reads, and its absence is the "no
  temperature" signal for those readers. The curve file is per-run metadata
  rewritten at startup, so it is still unlinked too. Neither has the mmap
  identity contract of the binaryfs counter.
- **`README.md`**: documents the persistence invariant next to the `seq`
  heartbeat.
- **Tests**: `nv_cleanup_side_effects` and `e2e_temp_enabled` now assert the
  counter survives cleanup with the same device/inode and value;
  `nv_mainloop_bfs_stale_file` asserts the next run reuses the inode and
  advances `seq` (plus external removal still recreates it) and keeps the
  legacy-text recovery case.

## 2026-12-23 20:22 WIB

### Test tooling: per-run test temp dir, always cleaned (TOP H1/H2)

- **`build.py`**: `test_tmpdir()` now creates a private `mkdtemp` directory
  per run instead of the shared `/tmp/nvspeed-tests-<uid>`; concurrent runs
  (worktrees, agents, fuzz + tests) no longer delete each other's files. An
  explicit `NVSPEED_TEST_TMPDIR` is still honoured and is never removed by
  cleanup. `run_legacy_nvml()`, `run_coverage()` and `run_sanitizers()` clean
  the directory in a `finally`, so a failed run no longer leaks it.
- **`test/tooling/test_build_tmpdir.py`**: unit tests for the lifecycle
  (distinct dir per process, env override kept, cleanup removes the private
  dir, cleanup on failure); `build.py test` runs them after the C suite.

No production logic changed.

## 2026-12-23 12:10 WIB

### Add lower hardware-range clamp test (test only)

- **`test/unit/nvspeed/nvspeed/nv_mainloop_clamp_hw_min_range.c`**: covers the
  `speed < nv[i].speed_min` arm in `nv_mainloop()`; the existing
  `nv_mainloop_clamp_hw_range` test only exercised the upper bound. Asserts the
  fan is commanded at the hardware minimum and `speed_last` is updated.

No production logic changed.

## 2026-12-22 23:51 WIB

### Clamp published temperature; fix `STEPDOWN_MAX == 0` and `EINTR` write retry

- **`nvspeed.c` `nv_mainloop()`**: an out-of-range whole-degree reading
  (e.g. a negative sensor value promoted to unsigned) is clamped to 999
  before publishing, so bogus 4+ digit values never reach the BFS/text IPC
  consumers. `nv_temp_bfs_write()` keeps its 0..999 contract assert.
- **`nvspeed.c` `nv_step()`**: `STEPDOWN_MAX == 0` now means "no ramp-down
  limit" (jump to the target) instead of "never ramp down". `nv_init()`
  validates through a variable so the unsigned comparison stays warning-free
  in the zero-stepdown variant; `config.def.h` documents the meaning.
- **`nvspeed.c` `nv_puts_len()`**: retries `write()` on `EINTR` and keeps the
  full `ssize_t` result instead of narrowing it to `int`.
- **Tests**: `nv_mainloop_over_max_temp` (published value is 999),
  `nv_step_zero_stepdown` (built with `NVSPEED_TEST_STEPDOWN_ZERO`),
  `nv_puts_len_eintr` (injected `EINTR`); the `nv_mainloop` >999 abort case
  is replaced by the clamp test while `nv_assert_failures` keeps the writer
  abort.

## 2026-12-22 22:12 WIB

### Add CBMC harnesses for `nv_step` and `c_utoa_lt3_p` (test tooling only)

- **`proofs/cbmc/nv_step_harness.c`**: CBMC proof of `nv_step()` over the
  full unsigned range (postconditions, `next <= max(speed, last)`,
  idempotence, monotonicity), the 0..255 fan-speed byte range, and the
  documented 0..100 percent range. `VERIFICATION SUCCESSFUL`
  (0 of 983 properties failed).
- **`proofs/cbmc/c_utoa_lt3_p_harness.c`**: CBMC proof for `num <= 999`:
  return pointer and length are 1..3 digits, the digits are exact, and no
  byte past the three documented buffer bytes is written.
  `VERIFICATION SUCCESSFUL` (0 of 607 properties failed).
- **`proofs/README.md`**: documents both harnesses, their commands, bounds
  and results next to the TLA+ model.

No production logic changed.

## 2026-12-22 21:30 WIB

### Add TLA+ ramp/lock model and a libFuzzer harness (test tooling only)

- **`proofs/README.md`, `proofs/tla/NvRampLock.tla` (+ `NvRampLock.cfg`,
  `NvRampLockBuggy.cfg`)**: bounded TLA+ model of the `nv_step` ramp with the
  hardware clamp and of the single-instance `flock`. The fixed config checks
  `TypeOK`, `RampInRange`, `NeverBelowTargetOrMax` and `MutualExclusion`
  (432 distinct states); the buggy config reproduces the unlink-before-close
  race (`MutualExclusion` violated at depth 4). Not referenced by `build.py`.
- **`test/fuzz/fuzz_pure.c`, `run.sh`, `coverage.sh`, `corpus/`**: one
  libFuzzer harness for `find_curve()` parsing, `c_utoa_lt3_p()` formatting
  and `nv_step()`, reusing the fixture/fake-NVML include pattern; seeds come
  from the unit tests. Kept out of the default build (`build.py` only
  discovers `test/unit` and `test/integration`). `.gitignore` ignores
  `/.fuzz/`.

No production logic changed.

## 2026-12-22 20:09 WIB

### Harden runtime-dir/curve permissions, keep the lock inode, capture errno before diagnostics

- `nvspeed.c`: `nv_mode_setup()` creates `NVSPEED_PATH` with `0700` and then
  verifies with `lstat()` that it is a directory owned by the effective user
  and not group/other writable (a world-writable runtime dir let a local user
  pre-create files that root later chmod()ed). The curve file is opened with
  `O_NOFOLLOW | O_CLOEXEC` and permissioned with `fchmod()` on that descriptor
  instead of `chmod()` by path, so a planted symlink is never followed
  (F3/NEW-04).
- `nvspeed.c`: `nv_mode_cleanup()` no longer unlinks the lock file.
  Unlinking it before/after closing could let a second instance lock the
  stale inode while a third locked a freshly created one, defeating the
  single-instance guarantee; the kernel releases the `flock` on close/exit.
  The runtime directory now persists because it keeps the lock file
  (NEW-01).
- `macros.h`: `DIE_ERRNO()` captures its `err` argument before the macro's
  `fprintf()`. stdio may change `errno` even on success, so
  `DIE_ERRNO(nv_ret, errno)` could report a clobbered value (NEW-09).
- Tests: cleanup tests now expect the persistent lock file, the signal
  evidence checks the lock is still present, curve permission failures go
  through `test_fchmod_fail`, and the curve test asserts no path `chmod()`.
- `test/reproduce/f3-runtime-dir-perms/`, `new-01-lock-unlink-race/`,
  `new-09-die-errno-order/`: standalone repros with before/after output.

## 2026-12-22 19:20 WIB

### Report only the real errno on fatal exits, drop dead code, document the heartbeat

- `nvspeed.c`: `nv_exit()` now takes an explicit `int err` (the errno captured
  right after the failing operation, or 0 for an NVML-only failure) instead of
  reading the global `errno`, which is often stale after a successful library
  call. Call sites with a meaningful errno (sigaction, open/fchmod, binaryfs
  writer open, curve/chmod writes) capture it before any `fprintf` that could
  clobber it; NVML-status-only sites pass 0.
- `macros.h`: `DIE_GRACEFUL` passes 0; new `DIE_ERRNO(nv_ret, err)` forwards a
  captured errno. Removed the unused `DIE` macro (no call site; `build.py`
  mapping removed with it).
- `config.def.h`: removed the unused `MIN_SPEED` macro.
- `nvspeed.c`: removed the dead `return -1` after `DIE_GRACEFUL` in
  `nv_temp_init()` and the impossible `nv_init() != 0` guard in `main()`
  (`nv_init()` returns 0 or exits).
- `README.md`, `config.def.h`, `nvspeed.c`: document the heartbeat contract -
  every publish bumps the counter `seq` once per `INTERVAL`, and readers treat
  3 unchanged sequences as stale.
- Tests: `nv_exit_errno_diagnostics.c` now also pins that a stale `errno` is
  not reported when no errno is passed; new `nv_init_failure_stale_errno.c`
  covers the same through `nv_init()`; `nv_exit_status_and_diagnostics.c`
  updated for the new signature.

## 2026-12-22 18:17 WIB

### Update the zero-device sequence expectation for the binaryfs seqlock

- `test/unit/nvspeed/nvspeed/nv_mainloop_zero_devices.c`: one publish now
  advances the binaryfs sequence by two (odd while writing, even once the
  value is consistent), so the test asserts `seq == 2` instead of `1`.

## 2026-12-22 18:12 WIB

### Handle zero-GPU calloc(0) (F11), nanosleep errors (F15), and O_CLOEXEC (F17)

- `nvspeed.c`: `nv_init()` only treats a NULL device array as fatal when
  `nv_device_count != 0`; `calloc(0, n)` may legally return NULL and zero
  devices is a valid configuration.
- `nvspeed.c`: `nv_mainloop()` checks `nanosleep()`: `EINTR` resumes the
  remaining time (unless a signal set `nv_quit`), and an invalid interval
  (`EINVAL`, e.g. `INTERVAL` with `tv_nsec >= 1e9`) is logged and replaced by
  1 s instead of busy-looping at 100% CPU.
- `nvspeed.c`: the temperature (`nv_temp_init`) and lock (`nv_mode_setup`)
  descriptors are opened with `O_CLOEXEC` so children do not inherit them.
- `test/include/nvspeed_fixture.h`: `nanosleep` is routed through a
  `test_nanosleep()` wrapper (EINVAL for invalid timespecs, call/last-request
  recording, optional immediate return) with the same reset hooks as the other
  shims.
- `test/unit/nvspeed/nvspeed/nv_init_zero_devices_calloc_null.c`,
  `nv_mainloop_nanosleep_einval.c`, `nv_fd_cloexec.c`: new tests (NULL
  `calloc(0)` with zero devices starts; an invalid interval is repaired; the
  lock and temp descriptors carry `FD_CLOEXEC`).
- `test/reproduce/f11-zero-gpu-calloc/`, `f15-nanosleep-einval/`,
  `f17-cloexec/`: standalone repros with the before/after output.

## 2026-12-22 16:53 WIB

### Extend the opt-in invariant assertions

- `nvspeed.c`: `NVSPEED_ASSERT` now also guards the curve-table accesses in
  `nv_init()` (`NVSPEED_CURVE_LEN > 0` and the loop index), the
  `nv`/`nv_device_count` pairing after `calloc()` (a zero-device `calloc(0)`
  may legitimately return NULL) and in `nv_cleanup()`'s postcondition, the
  published temperature range (0..999) before the IPC write and inside
  `nv_temp_bfs_write()`, and the `global_fd_temp` descriptor returned by
  `nv_temp_init()`. Assertions stay opt-in (`ENABLE_ASSERTS`), so release
  behavior is unchanged.
- `test/unit/nvspeed/nvspeed/nv_assert_failures.c`: abort cases for a
  mainloop temperature above 999 and `nv_temp_bfs_write(1000)`, plus the 999
  boundary exercised as a valid input.

## 2026-12-22 16:44 WIB

### Survive fanless GPUs (F8), fix the STEPDOWN curve check (F12), tighten signal tests

- `nvspeed.c`: `nv_init()` now skips a GPU whose fan queries return
  `NVML_ERROR_NOT_SUPPORTED` (fanless/laptop GPUs) instead of exiting; other
  error codes stay fatal. `nv_mainloop()` still reads its temperature but
  commands no fan speed (`num_fans == 0`), so the daemon starts and controls
  the remaining GPUs.
- `nvspeed.c`: the `STEPDOWN_MAX` guard uses the effective minimum fan speed
  (`max(curve minimum, hardware minimum)`) instead of `curve[0]`, which
  assumed a monotonic curve and rejected valid low-idle curves. `nv_step()`
  already saturates at zero, so the guard now only rejects when the lowest
  speed that can be commanded is itself below `STEPDOWN_MAX`.
- `test/include/fake_nvml.h`: added `NVML_ERROR_NOT_SUPPORTED` and a
  per-device `unsupported_mask` for the fan queries.
- `test/unit/nvspeed/nvspeed/nv_init_fanless_device.c`,
  `nv_init_low_idle_curve.c`: new tests (skip + no fan writes for the fanless
  device; a low-idle curve starts). The STEPDOWN failure cases in
  `nvspeed_fixture.h` and `test/integration/nvspeed/nvspeed/main_error_paths.c`
  pin `min_speed = 0` so the guard is still exercised.
- `test/unit/nvspeed/nvspeed/nv_sig_setup_installs_handlers.c`: asserts no
  `SA_RESTART` and an empty mask for every installed handler, not just the
  handler pointer.
- `test/reproduce/f8-fanless-gpu/`, `test/reproduce/f12-stepdown-curve-min/`:
  standalone repros showing exit status 1 before and 0 after the fixes.

## 2026-12-22 15:39 WIB

### Complete signal handling with sigaction (F10) and clean the notemp log (AUDIT-1)

- `nvspeed.c`: `nv_sig_setup()` installs `nv_sig_handler` for SIGTERM, SIGINT,
  SIGHUP and SIGQUIT with `sigaction()` (empty mask, no `SA_RESTART`) instead
  of `signal()`, and ignores SIGPIPE so a closed IPC reader cannot kill the
  daemon. SIGQUIT now runs the graceful cleanup instead of leaving the lock.
- `test/include/nvspeed_fixture.h`: `sigaction` is routed through a
  `test_sigaction()` wrapper (same failure injection counters as the old
  `signal` wrapper); `build.py` saves/restores SIGQUIT and SIGPIPE around each
  generated runner. Signal tests cover SIGQUIT and the ignored SIGPIPE.
- `build.py`: `nvspeed-notemp-stderr.log` added to `TEST_TMP_FILES` so
  `cleanup_test_tmpdir()` removes the log the notemp fixture writes
  (AUDIT-1).
- `test/reproduce/f10-signal-handling/`: shows SIGPIPE at `SIG_DFL` (child
  killed by signal 13) and `SA_RESTART` set by `signal()` before the fix.

## 2026-12-22 14:05 WIB

### IPC temperature-write failures are non-fatal (F9)

- `nvspeed.c`: `nv_temp_write()` and `nv_temp_bfs_write()` report a failed
  write or truncate on stderr and return -1 instead of exiting through
  `DIE_GRACEFUL`. The mainloop keeps regulating fans and retries (binaryfs
  documents that the next `bfs_write` retries whatever failed); readers
  already tolerate a missing or stale writer.
- Tests that encoded the fatal contract now expect a successful exit with a
  diagnostic: `nv_temp_bfs_write_failure`, `nv_temp_bfs_write_busy`,
  `nv_temp_bfs_write_eacces`, `nv_temp_write_ftruncate_failure`,
  `nv_temp_write_pwrite_failure`, `nv_temp_write_pwrite_zero`, and the
  `ERR_BFS_OPEN` case of `main_error_paths`.
- `test/reproduce/f9-ipc-write-nonfatal/`: when `pwrite` returns 0 the child
  exits 1 before the fix and 0 after it.

## 2026-12-22 13:57 WIB

### Compile-time check for fan curve table lengths (F7)

- `nvspeed.c`: after `NVSPEED_CURVE_LEN`, negative-length array typedefs
  require the high and default tables to have the medium table's length;
  `nvspeed-print.c` does the same for `table_len`. A mismatched `config.h`
  now fails to compile instead of indexing a shorter table out of bounds
  (or silently truncating a longer one) at run time.
- `test/reproduce/f7-curve-len/`: AddressSanitizer repro that indexes a
  table one entry shorter than the medium table using `NVSPEED_CURVE_LEN`.

## 2026-12-22 13:30 WIB

### Release the single-instance lock after NVML teardown (AUDIT-3)

- `nvspeed.c`: `nv_cleanup()` now runs `nv_mode_cleanup()` (unlink runtime
  files, close the lock fd, rmdir) after restoring the fan policy and
  `nvmlShutdown()`, so a second instance cannot start while the first is
  still resetting the hardware.
- `test/reproduce/audit-lock-release-race/` blocks the first instance inside
  `nvmlShutdown()` and checks that a second `nv_mode_setup()` is refused.

## 2026-12-22 13:26 WIB

### Refuse a symlinked legacy temp file and fchmod the opened fd (AUDIT-2)

- `nvspeed.c`: `nv_temp_init()` opens `NVSPEED_FILE_TEMP` with `O_NOFOLLOW`
  and applies the 0644 mode with `fchmod()` on the returned fd instead of
  `chmod()` on the path. A symlink planted in the world-writable runtime
  directory is refused and cannot redirect the root daemon's chmod or writes.
- Test tooling: the fixture wraps `fchmod` (`test_fchmod_fail`) and
  `nv_temp_init_chmod_failure.c` injects the failure there.
  `test/reproduce/audit-legacy-temp-symlink/` demonstrates the attack.

## 2026-12-22 13:20 WIB

### Clamp commanded fan speed to the hardware range (F4)

- `nvspeed.c`: `nv_ty` now caches `speed_min`/`speed_max` from
  `nvmlDeviceGetMinMaxFanSpeed()` (previously queried and discarded), and
  `nv_mainloop()` clamps the stepped speed into that range before calling
  `nvmlDeviceSetFanSpeed_v2()`.
- Tests: `nv_mainloop_clamp_hw_range.c` covers the clamp; tests that build
  device state by hand set the range; the curve-boundary test neutralizes it
  because it covers indexing. `test/reproduce/f4-hw-fan-range/` demonstrates
  the bug.

## 2026-12-22 12:37 WIB

### Legacy NVML temperature variant (test/build tooling only)

- `build.py`: new `test-legacy-nvml` command. It writes a
  `.test/legacy-nvml/config.h` copy with `USE_NVML_DEVICEGETTEMPERATUREV` set
  to 0 and pre-includes it, builds the suite into `.test/bin-legacy-nvml` via
  `build-legacy-nvml.ninja`, then runs every group. Mirrors cfan's
  `check-legacy-nvml` overlay; `run_tests` was split into `run_groups`.
- Tests made API-agnostic so both variants pass: the temperature-call counter
  in `nv_mainloop_immediate_increase.c` and the partial-state hook/failure
  injection in `nv_mainloop_multidev_temp_failure.c`, and
  `mainloop_temp_failure_no_temp.c` now sets both temperature failure flags.
- `nv_mainloop_negative_temp.c` returns early under the legacy API: that API
  reports an unsigned temperature, so the signed negative reading it guards
  cannot be represented there.

No production source, header or config was modified.

## 2026-12-22 12:00 WIB

### Zero-length write coverage (test-only)

- `test/include/nvspeed_fixture.h`: new `test_write_zero` / `test_pwrite_zero`
  switches make the wrapped `write`/`pwrite` return 0 without touching the fd;
  both reset in `test_reset_all`.
- `test/unit/nvspeed/nvspeed/nv_temp_write_pwrite_zero.c`: a zero return from
  `pwrite` reaches the fatal path in `nv_temp_write`.
- `test/unit/nvspeed/nvspeed/nv_puts_len_write_zero.c`: a zero return from
  `write` fails `nv_puts_len`, closes the fd, and leaves an empty file.

Test-only change: no production source, header, config or existing test was
modified.

## 2026-12-22 11:49 WIB

### Extra coverage for binaryfs and cleanup edge cases (test-only)

- `test/unit/nvspeed/nvspeed/nv_temp_bfs_write_busy.c`: a second writer
  attaching while another process holds the binaryfs flock reaches the
  `-EBUSY` fatal path in `nv_temp_bfs_write`.
- `test/unit/nvspeed/nvspeed/nv_temp_bfs_write_eacces.c`: an existing counter
  file without write permission reaches the `EACCES` fatal path.
- `test/unit/nvspeed/nvspeed/nv_cleanup_zero_fans.c`: cleanup with devices
  that report zero fans restores no policy, still shuts NVML down, and frees
  the device array.

Test-only change: no production source, header, config or existing test was
modified.

## 2026-12-22 10:53 WIB

### Regression tests for reproduced daemon defects (test-only)

Wires the `test/reproduce/` findings into the normal suite so a regression
fails `python3 build.py test`:

- **F1**: `test/integration/nvspeed/nvspeed/stale_lock_takeover.c` - a
  SIGKILLed lock holder leaves the lock file behind; a new instance takes
  over (the kernel released the flock) and replaces the stale curve metadata.
  Rejection of a second live instance stays guarded by
  `test_spec_nv_mode_setup_failure_paths`.
- **F5**: `test/unit/nvspeed/nvspeed/nv_mainloop_negative_temp.c` - a -1 C
  NVML reading is clamped to 0: the coldest curve entry is applied and 0 is
  published through binaryfs (not `UINT_MAX` and the hottest entry).
- **F6**: the custom-curve startup success case in
  `test/unit/nvspeed/nvspeed/nv_assert_failures.c` (already in the working
  tree) guards the fix.
- **F16**: `test/unit/nvspeed/nvspeed/nv_cleanup_legacy_fd.c` - cleanup
  closes the legacy temp fd, and a second cleanup does not call
  `nvmlShutdown` again; idempotence in the binaryfs build is covered by
  `test_spec_nv_cleanup_side_effects`.

Test-only change: no production source, header, config or existing test was
modified.

## 2026-12-22 10:47 WIB

### Fix reproduced daemon defects: stale lock, negative temp, custom curve, cleanup

- **F1 (stale lock)**: `nv_mode_setup()` now takes a non-blocking `flock()`
  on a process-lifetime fd instead of relying on `O_EXCL`. The kernel
  releases the lock on any exit (including SIGKILL), so a killed daemon no
  longer blocks restarts, while a second live instance still reports
  "another instance is already running". A pre-existing lock also lets
  startup remove the stale curve file. `nv_mode_cleanup()` closes the fd,
  and `nv_sig_setup()` handles SIGQUIT like TERM/INT/HUP.
- **F5 (negative temperature)**: the `nvmlDeviceGetTemperatureV` wrapper
  clamps a negative signed reading to 0 before the unsigned cast, so the
  mainloop no longer selects the hottest curve, commands 100% fan, or
  publishes `UINT_MAX` through binaryfs.
- **F6 (custom `FAN_CURVE_DEFAULT`)**: `nv_mode_setup()` tolerates `ENOENT`
  from the curve `chmod` when no curve file was written, and the main
  contract assert now only requires a non-NULL curve. A custom default
  starts instead of aborting.
- **F16 (cleanup)**: `nv_cleanup()` closes the legacy temp fd, resets
  `nv_inited` and `nv_device_count`, and is idempotent (no second
  `nvmlShutdown`).

Files: `nvspeed.c`; tests updated where the old contract encoded the bug:
`test/include/nvspeed_fixture.h`,
`test/integration/nvspeed/nvspeed/main_failure_modes.c`,
`test/integration/nvspeed/nvspeed/main_contract_aborts.c`,
`test/unit/nvspeed/nvspeed/nv_assert_failures.c`,
`test/unit/nvspeed/nvspeed/nv_cleanup_side_effects.c`,
`test/unit/nvspeed/nvspeed/nv_nvmlDeviceGetTemperature_success.c`.

Verified with `python3 build.py test` (6 binaries PASS) and the four
`test/reproduce/` repros (all now show the corrected behavior).

## 2026-12-21 23:58 WIB

### Unit tests for zero-device mainloop and CRLF curve name

- **`test/unit/nvspeed/nvspeed/nv_mainloop_zero_devices.c`**: with
  `nv_device_count = 0` and `nv = NULL`, one `nv_mainloop` iteration makes no
  NVML temperature/fan calls, publishes BFS value 0 and bumps `seq` once. A
  repeating `SIGALRM` timer sets `nv_quit` during the first (lengthened)
  sleep so exactly one iteration runs.
- **`test/unit/nvspeed-print/nvspeed-print/find_curve_crlf.c`**: a curve file
  containing `medium\r\n` falls back to `FAN_CURVE_DEFAULT` because only the
  trailing `\n` is stripped, leaving the unknown name `medium\r`.

Test-only change: no production source, header, config or existing test was
modified.

## 2026-12-21 23:41 WIB

### Standalone reproductions for bug findings (test-only)

- **`test/reproduce/f1-stale-lock/`**: SIGKILLed daemon leaves the empty
  `O_EXCL` lock; the next start exits 1 with "another instance is already
  running" until the file is removed.
- **`test/reproduce/f5-negative-temp/`**: NVML reporting -1 C is cast to
  `UINT_MAX`, selects the hottest curve (100% fan) and publishes 4294967295
  through binaryfs.
- **`test/reproduce/f6-custom-default-curve/`**: a custom
  `FAN_CURVE_DEFAULT` writes no curve file, then `chmod` fails and `nv_exit`
  terminates; assert builds abort at `nvspeed.c:937` first.
- **`test/reproduce/f16-double-cleanup/`**: a second `nv_cleanup()` calls
  `nvmlShutdown()` a second time because `nv_inited` is never cleared.

Each directory has its own `README.md` with the exact build/run command,
observed output, root-cause analysis, reproducibility and fix direction. The
repros are standalone and are not wired into the default suite; binaries are
built outside the repo. No production source, header, config or existing test
was changed.

## 2026-12-21 15:32 WIB

### Integration coverage: deterministic children and new error-path tests

- **`test/integration/nvspeed/nvspeed/main_failure_modes.c`**: case 6 now
  fails both temperature APIs (`fail_temp` and `fail_temp_v`). With the V API
  enabled the old case read a valid temperature and looped forever, so the
  coverage run could never finish.
- **`test/include/nvspeed_fixture.h`**, **`test/integration/nvspeed/nvspeed/signal_lock_integration.c`**,
  **`build.py`**: the signal/lock child creates a `nvspeed-ready` marker after
  installing its handlers; the parent waits for that marker instead of just the
  lock file. Signalling in the old window could be lost (SIGINT is inherited
  ignored), leaving the child spinning. `build.py` also cleans up the marker.
- **`test/integration/nvspeed/nvspeed/main_error_paths.c`**: new integration
  contracts for high-curve write failure, chmod and mkdir failures, each
  `nv_init` NVML failure, the STEPDOWN_MAX guard, binaryfs publish failure,
  fan-policy restore failure, cleanup without devices, `nv_puts_len`
  write/close failures, and `nv_sig_setup` failures.
- **`test/integration/nvspeed-print/nvspeed-print/main_print_error_paths.c`**:
  new contracts for curve read/close failures through the real entry point and
  for every `print_table` marker width.

Measured with `python3 build.py coverage` (production sources only):
integration lines 88.2% -> 98.1%, branches 67.6% -> 77.1%; unit stays 98.1%
lines / 86.0% branches (remaining unit branches are unreachable asserts).
Overall 98.1% lines / 86.0% branches.

## 2026-12-20 23:21 WIB

### NVSPEED_ASSERT gated only by ENABLE_ASSERTS

- **`macros.h`**: `NVSPEED_ASSERT(cond)` now expands to `assert(cond)` when
  `ENABLE_ASSERTS` is defined and to `((void)0)` otherwise. The wrapper no
  longer consults `NDEBUG`; the opt-in test macro is the only gate, so
  `-DENABLE_ASSERTS -DNDEBUG` is no longer a special case.
- **`build.py`**: Removed `-DNDEBUG` from the `release` profile compile flags.
  Release stays assert-free because it does not define `ENABLE_ASSERTS`; the
  `dev` profile and all test/coverage/sanitizer compilations still append
  `-DENABLE_ASSERTS`. No `-UNDEBUG` is used.

Verified with a preprocess probe: no defines gives `((void)0)`, while
`-DENABLE_ASSERTS` expands the real `assert`. `nm` shows no `__assert_fail` in
the release `nvspeed` binary and a reference in the test objects.

## 2026-12-20 23:06 WIB

### Opt-in debug asserts (`ENABLE_ASSERTS`)

- **`macros.h`**: `NVSPEED_ASSERT(cond)` is now disabled by default. It expands
  to `assert(cond)` only when the test-mode macro `ENABLE_ASSERTS` is defined
  and `NDEBUG` is not; otherwise it expands to `((void)0)` without evaluating
  `cond`. Release stays assert-free because it always defines `NDEBUG`.
- **`build.py`**: The `release` profile still appends `-DNDEBUG`; the `dev`
  profile appends `-DENABLE_ASSERTS`. Test compilations drop any inherited
  `-DNDEBUG` and append `-DENABLE_ASSERTS` instead of the old `-UNDEBUG`, so
  test, coverage and sanitizer builds opt in explicitly. Added the missing
  `spec_macro_NVSPEED_ASSERT` coverage mapping.
- **`test/unit/macros/macros/macros_assert_gating.c`**: New contract that
  refuses to compile unless the test build defines `ENABLE_ASSERTS` and leaves
  `NDEBUG` undefined, then proves with a volatile counter that
  `NVSPEED_ASSERT` evaluates its condition exactly once.

Verified: `build.py test` passes (6 binaries, 75 ok, 6 PASS). `nm` shows no
`__assert_fail` in the release `nvspeed` binary, while test objects (including
`macros_assert_gating.o`) reference it. Preprocessing a probe gives `((void)0)`
with no defines, `-DNDEBUG`, or `-DENABLE_ASSERTS -DNDEBUG`, and the real
`assert` expansion only with `-DENABLE_ASSERTS` alone.

## 2026-12-20 22:29 WIB

### NVSPEED_ASSERT wrapper

- **`macros.h`**: Added `NVSPEED_ASSERT(cond)`. With `NDEBUG` it expands to
  `((void)0)` and does not evaluate `cond`; otherwise it delegates to
  `assert(cond)`, which evaluates `cond` once and prints
  file:line:function plus the failed expression to stderr before aborting.
  Callers must keep `cond` free of side effects.
- **`nvspeed.c`**: Converted all 53 bare `assert()` call sites to
  `NVSPEED_ASSERT()` and dropped the now-redundant `<assert.h>` include
  (`macros.h` provides it). `assert()` now appears only in the wrapper.

NDEBUG wiring in `build.py` is unchanged: release stays assert-free and
test/dev compilations stay assert-enabled. Verified with `nm`: the release
`nvspeed` binary has no `__assert_fail`, while a test object and binary do.
`build.py test`: 6 binaries, 74 ok, 6 PASS. No assertions fired.

## 2026-12-20 21:47 WIB

### Debug asserts and release NDEBUG

- **`nvspeed.c`**: Added 53 `assert()` contracts in production paths:
  `nv_nvmlDeviceGetTemperature` (non-NULL device/temp), `nv_init` (uninitialised
  globals, device handle, `min <= max`, fan-speed range, loop bounds),
  `nv_step` (exact ramp result), `c_utoa_lt3_p` (buffer and 0-999 range),
  `nv_temp_init`/`nv_temp_write` (fd, buffer, size and short-write bounds),
  `nv_temp_bfs_write`, `nv_mainloop` (curve pointer, max-temperature and curve
  index invariants, loop bounds), `nv_puts_len`, `nv_mode_setup`, `main`, and
  the `nv_cleanup` postcondition. None has side effects.
- **`build.py`**: The `release` profile now appends `-DNDEBUG`; the `dev`
  profile does not. Test compilations append `-UNDEBUG` after the profile
  flags, so asserts stay enabled in `build.py test` even under the default
  release profile. Coverage/sanitizer flag sets are unchanged and keep
  asserts enabled.
- One initial `assert(speed <= 100)` in `nv_step` fired in
  `nv_mainloop_curve_boundaries`, which deliberately drives a synthetic
  0..255 curve through the loop. It was a too-strong assert (the function
  does not clamp speeds), not a bug; it was replaced by the exact ramp
  invariants (`next == speed || next == low`). No real bugs were found.

Verified: `build.py test` (6 binaries, 74 ok, 6 PASS), release and dev
`build.py build` both clean; release objects have no `__assert_fail` reference.

## 2026-12-20 14:17 WIB

### Coverage command and focused unit tests

- **`build.py`**: New `coverage` command. It builds only the unit suites with
  `-O0 -g --coverage` (LTO/analyzer/`-march=native` dropped) into
  `test/build-coverage/` and `test/bin-coverage/`, runs them, then reports
  gcovr line+branch coverage for `nvspeed.c` and `nvspeed-print.c`. Test
  groups can now be relocated to separate output roots, and `write_ninja` can
  emit an auxiliary ninja file without production targets.
- **`build.py`**: gcovr is driven through a small generated gcov wrapper. The
  JSON intermediate format has no branch numbers, and block ids differ between
  the binaryfs and legacy-text builds, so branches from the same line compiled
  in many translation units could not be merged; the classic text format keeps
  branch numbers. Unit coverage went from 75.5% to 99.3% branches once the
  merge was correct (same tests).
- **`test/include/nvspeed_fixture.h`**: Added `signal`/`calloc` failure
  injection, an over-long `NVSPEED_PATH` mode, and gcov counter flushing before
  `_Exit`/`_exit` so child-only error paths are recorded.
- **New unit tests**: `main_paths`, `nv_sig_handler_sets_quit`,
  `nv_sig_setup_failure_paths`, `nv_init_calloc_failure`,
  `nv_temp_bfs_write_failure`, `nv_mainloop_bfs_open_failure`,
  `nv_mainloop_bfs_path_too_long`, `nv_mainloop_temp_fd_reopen`,
  `nv_mode_setup_mkdir_success`, `nv_mode_setup_high_write_failure`,
  `main_print_success_unit`; `c_utoa_lt3_p_boundaries` now drives all values
  through `nv_temp_write` from one call site.

Baseline vs final unit coverage: lines 84.3% -> 97.8%, branches 80.6% -> 99.3%.
Remaining misses are unreachable: `nvspeed.c:352` (brace after `_Exit`),
`560`/`603`/`611`/`647` (returns after `DIE_GRACEFUL`), `886` and its branch
`885` (`nv_init` never returns non-zero).

Verified: `build.py test` (6 binaries, 74 ok, 6 PASS), `build.py spec-check`.

## 2026-12-18 00:26 WIB

### binaryfs sequence heartbeat

`binaryfs.h` now exposes an atomic `seq` that every `bfs_write` bumps, so
readers (`cfan`, `dwmblocks-fast`) can detect a dead or hung nvspeed instead of
serving a stale temperature forever.

- **`nvspeed.c`**: In binaryfs mode the mainloop publishes every iteration
  (not only when the max temperature changes), so `seq` advances every
  `INTERVAL`. The text backend keeps its on-change write.
- **`test/unit/nvspeed/nvspeed/nv_mainloop_bfs_seq_heartbeat.c`**: New
  regression test: a constant temperature across two loops still bumps `seq`.
- **`test/include/nvspeed_fixture.h`**: Added `test_bfs_read_seq`.

Verified: `build.py test` (6 binaries, 63 ok, 6 PASS), `build.py spec-check`.

## 2026-12-17 23:31 WIB

### Regression tests for the binaryfs temperature IPC

- **`test/unit/nvspeed/nvspeed/nv_mainloop_publish_zero_temp.c`**: Asserts the
  first sample is published even at 0 °C (guards the `last_max` sentinel fix).
- **`test/unit/nvspeed/nvspeed/nv_mainloop_bfs_stale_file.c`**: Asserts a legacy
  text file at the counter path is replaced by the writer, and that a removed
  counter is recreated on the next run.
- **`test/include/nvspeed_fixture.h`**: Zero-initialises the local binaryfs
  reader handle (binaryfs now requires it) and closes the writer between
  repeated `nv_mainloop` runs.

Verified: `build.py test` (6 binaries, 62 ok, 6 PASS), `build.py spec-check`.

## 2026-12-17 22:45 WIB

### Fixed product bugs in `nvspeed.c`

- **`nv_puts_len` / `nv_temp_init`**: pass an explicit `open()` mode
  (`0600` for runtime files, `0644` for the temperature file) instead of
  relying on an omitted variadic argument; the existing `chmod` calls are
  kept.
- **`nv_temp_write`**: treat `ftruncate()` failure as fatal and retry
  `pwrite()` until the whole buffer is written instead of accepting a short
  write as success.
- **`nv_puts_len`**: retry `write()` until every byte is written or an error
  occurs.
- **`nv_mainloop`**: clamp out-of-range temperatures to the last fan-curve
  entry instead of indexing past the 120-entry tables; release the previous
  temp fd / binaryfs writer mapping when re-entered; the first sample
  (including 0 degrees C) is always published.
- **`nv_cleanup`**: set `nv = NULL` after `free()`.
- **`nv_exit`**: always exits with failure. It is only reached from error
  paths, so an `NVML_SUCCESS` value (e.g. from a `chmod` failure or the
  `STEPDOWN_MAX` validation) no longer yields a successful exit status.
- **`main`**: reject extra CLI arguments with usage text and failure.

Affected files: `nvspeed.c`, `test/include/nvspeed_fixture.h`,
`test/integration/nvspeed/nvspeed/main_cli_modes.c`,
`test/integration/nvspeed-notemp/nvspeed/temp_output_disabled.c`,
`test/integration/nvspeed-notemp/nvspeed/multi_device_no_temp_output.c`,
`test/unit/nvspeed/nvspeed/nv_exit_status_and_diagnostics.c`,
`test/unit/nvspeed/nvspeed/nv_mainloop_curve_boundaries.c`,
`test/unit/nvspeed/nvspeed/nv_cleanup_side_effects.c`,
`test/unit/nvspeed/nvspeed/nv_cleanup_policy_restore_failure.c`,
`test/unit/nvspeed/nvspeed/nv_temp_init_success.c`,
`test/unit/nvspeed/nvspeed/nv_temp_write_ftruncate_failure.c`,
`test/unit/nvspeed/nvspeed/nv_mode_setup_success_curves.c`,
`test/unit/nvspeed/nvspeed/nv_puts_len_zero_length.c`,
plus new tests `nv_puts_len_partial_write.c`, `nv_temp_write_partial_pwrite.c`,
`nv_mainloop_zero_temp_first_write.c`, `nv_mainloop_temp_fd_reuse.c`, and
`nv_mainloop_bfs_fd_reuse.c` under `test/unit/nvspeed/nvspeed/`.

Verified: `build.py test` (6 binaries, 60 ok lines, 6 PASS lines),
`build.py spec-check` (48 anchors, 60 test functions), `mypy build.py`, and
`build.py build` all pass. No commits or pushes were made.

## 2026-12-17 22:28 WIB

### GPU temperature IPC now uses binaryfs by default

`nv_mainloop` publishes the max GPU temperature as an `int64_t` (whole
degrees Celsius) through `../binaryfs/binaryfs.h` at
`/tmp/nvspeed/temp.bfs`. Readers (`cfan`, `dwmblocks-fast`) use
`bfs_read_weak()` and never block. The legacy millidegree text file backend
(`NVSPEED_PRINT_TEMP`) is kept as an alternative.

- **`config.def.h` / `config.h`**: Added `NVSPEED_TEMP_BFS` (default `1`) and
  `NVSPEED_FILE_TEMP_BFS "temp.bfs"`; `NVSPEED_PRINT_TEMP` now defaults to `0`.
- **`nvspeed.c`**: Replaced the text descriptor writer with a
  `bfs_writer_ty` (`global_bfs_temp`) and `nv_temp_bfs_write()`; the text
  `nv_temp_init()`/`nv_temp_write()` path stays compiled under
  `NVSPEED_PRINT_TEMP`. `last_max` starts at `(unsigned int)-1` so the first
  sample (even 0 °C) is published. `nv_mode_cleanup()` unlinks both counters
  so readers detach on a clean shutdown; `nv_cleanup()` closes the writer.
  Enabling both backends is a compile error.
- **`build.py`**: Adds `-I../binaryfs`, tracks `../binaryfs/binaryfs.h`, and
  maps the new spec anchors.
- **Tests**: The temp writer contracts run on the binaryfs backend against a
  `bfs_reader_ty`; the kept text backend is still covered by the
  `NVSPEED_TEST_TEXT_IPC` variants (init/write/length/truncate/pwrite).

Verified: `build.py build`, `build.py test` (6 binaries, 55 ok, 6 PASS),
`build.py spec-check`.

## 2026-12-17 18:33 WIB

### Fixed strict mypy regressions in `build.py`

The `wip: ?` commit's new `discover_test_groups()` code failed the repo's
strict `mypy.ini` check (10 errors): `TEST_DEF_PATTERN.findall()` inferred as
`list[Any]`, and the untyped `sorted(..., key=lambda ...)` calls were reported
as `Callable[[Any], Any]` under `disallow_any_expr`.

- **`build.py` `discover_test_groups()`**: Replaced `findall()` with
  `finditer()` + `cast(str, match.group(1))`, matching the existing pattern
  used in `spec_check()`.
- **`build.py`**: Added typed `case_function()` / `group_slug()` sort-key
  helpers and used them instead of lambdas.

Verified: `mypy build.py` passes, `build.py test` (6 binaries, 39 ok, 6 PASS),
`build.py spec-check`, `build.py build`/`all` all pass. No test sources or
production logic changed.

## 2026-11-27

### Test rigor phase

- Added `TEST-PLAN.md` and Doxygen contracts for `macros.h`, `nv_ty`, globals,
  and fan-curve config tables.
- Added `tests/fake_nvml.h` plus direct `nv_step`/`nv_mainloop` coverage,
  file/NVML failure injection, exact CLI/print output checks, signal/lock and
  temperature E2E tests, and a `NVSPEED_PRINT_TEMP 0` compile-time variant.
- Replaced tautological assertions with observable state/call/output checks:
  38 active tests and 194 rigorous assertions, up from 21 active tests and 58
  rigorous assertions.
- Wired `test`, `test_print`, and `test_notemp` into the Makefile `test` target
  and `clean` rule. No production logic was changed.

## 2026-07-04

### Fixed lock file cleanup

- **`nvspeed.c` `nv_cleanup()`**: Moved `nv_mode_cleanup()` before NVML fan restore loop — lock files are removed first, so a fan restore failure cannot orphan them. Changed fan restore failure from fatal `DIE()` to non-fatal `fprintf` to prevent recursion and ensure cleanup completes.
- **`nvspeed.c` `nv_mode_setup()`**: Changed `exit(EXIT_FAILURE)` to `nv_exit(nv_ret)` for curve file and chmod failures after lock creation.
- **`nvspeed.c` `nv_temp_init()`**: Changed `exit(EXIT_FAILURE)` to `DIE_GRACEFUL(nv_ret)` for chmod failure.
- **`nvspeed.c` `nv_sig_setup()`**: Changed `DIE(nv_ret)` to `DIE_GRACEFUL(nv_ret)` and added `SIGHUP` handler.
