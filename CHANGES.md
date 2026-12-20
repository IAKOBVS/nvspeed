# Changelog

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
