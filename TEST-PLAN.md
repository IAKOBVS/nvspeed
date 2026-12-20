# TEST-PLAN — nvspeed rigor phase

Date: 2026-11-27. Scope: tests/harnesses, documentation/contract comments, and
minimal Makefile test wiring only. No production logic is changed.

## Baseline

Commands run before any edit:

- `make clean >/dev/null && make test` → PASS.
- 21 `T_RUN` tests in `tests/tests.c`; 3 dormant tests in `tests/test_print.c`
  (never compiled by the `test` target).
- 57 `T_ASSERT` lines in `tests/tests.c` plus 9 in `tests/test_print.c`.
  Vacuous assertions found at `tests/tests.c:134`, `:206`, `:246`, `:270`,
  `:284`, `:297` and `tests/test_print.c:39`, `:54`.
- 18 documented function contracts (15 in `nvspeed.c`, 3 in `nvspeed-print.c`).
  Only `c_utoa_lt3_p` and `nv_temp_write` have meaningful coverage.
  `nv_step` and `nv_mainloop` were exercised only by `T_ASSERT(1)`.
- 0 Doxygen contracts in `macros.h`; `nv_ty` and all file-scope globals lack
  contracts.

Definition used for the final count: a *rigorous assertion* is an assertion
that checks an observable value, filesystem state, recorded call, exact output,
or exact process/status outcome. `T_ASSERT(1)`, `T_ASSERT(MIN_SPEED >= 0)`,
`WIFEXITED || WIFSIGNALED`, and assertions that accept known failure codes as
success are not rigorous.

## 1. Inventory and current status

### `nvspeed.c` functions

| Function | Location | Contract | Current test | Quality |
|---|---|---|---|---|
| `nv_nvmlDeviceGetTemperature` | `nvspeed.c:46` | yes (`spec_nv_nvmlDeviceGetTemperature`) | `tests/tests.c:199` | vacuous `T_ASSERT(1)`; no NVML call verification |
| `nv_mode_cleanup` | `nvspeed.c:92` | yes (`spec_nv_mode_cleanup`) | `tests/tests.c:169` | only "does not crash"; no unlink/rmdir proof |
| `nv_cleanup` | `nvspeed.c:120` | yes (`spec_nv_cleanup`) | `tests/tests.c:226`, `:234` | `nv == NULL` re-asserted; no free/shutdown/fan restore proof; hides dangling `nv` |
| `nv_exit` | `nvspeed.c:158` | yes (`spec_nv_exit`) | `tests/tests.c:210` | child status only, no stderr/exit-code precision |
| `nv_sig_handler` | `nvspeed.c:187` | yes (`spec_nv_sig_handler`) | `tests/tests.c:140`, `:148` | solid |
| `nv_sig_setup` | `nvspeed.c:212` | yes (`spec_nv_sig_setup`) | `tests/tests.c:156` | solid; handlers never restored |
| `nv_init` | `nvspeed.c:241` | yes (`spec_nv_init`) | `tests/tests.c:274` | vacuous; any child outcome accepted |
| `nv_step` | `nvspeed.c:301` | yes (`spec_nv_step`) | `tests/tests.c:243` | vacuous `T_ASSERT(MIN_SPEED >= 0)`; never invoked |
| `c_utoa_lt3_p` | `nvspeed.c:335` | yes (`spec_c_utoa_lt3_p`) | `tests/tests.c:25`, `:35`, `:44` | solid for 0/5/99/100; missing 10/999 |
| `nv_temp_init` | `nvspeed.c:371` | yes (`spec_nv_temp_init`) | `tests/tests.c:111` | accepts child exit codes 4/5/6 as success |
| `nv_temp_write` | `nvspeed.c:407` | yes (`spec_nv_temp_write`) | `tests/tests.c:56`, `:72`, `:91` | solid; no ftruncate failure or 999 boundary |
| `nv_mainloop` | `nvspeed.c:445` | yes (`spec_nv_mainloop`) | `tests/tests.c:267` | vacuous `T_ASSERT(1)`; never invoked |
| `nv_puts_len` | `nvspeed.c:509` | yes (`spec_nv_puts_len`) | `tests/tests.c:176`, `:193` | solid happy path/bad path; missing len=0, O_EXCL, write/close failures |
| `nv_mode_setup` | `nvspeed.c:543` | yes (`spec_nv_mode_setup`) | `tests/tests.c:250` | lock collision only, wrote to real `/tmp/nvspeed`; no content/chmod proof |
| `main` (nvspeed) | `nvspeed.c:599` | yes (`spec_main_nvspeed`) | `tests/tests.c:288` | only `WIFEXITED`, no stderr/stdout/exit code or curve selection |

### `nvspeed-print.c` functions

| Function | Location | Contract | Current test | Quality |
|---|---|---|---|---|
| `print_table` | `nvspeed-print.c:31` | yes (`spec_print_table_nvspeed_print`) | `tests/test_print.c:13` (dormant) | size > 0 only; no exact output/boundaries |
| `find_curve` | `nvspeed-print.c:99` | yes (`spec_find_curve_nvspeed_print`) | `tests/test_print.c:28` (dormant) | vacuous; any child outcome accepted |
| `main` (nvspeed-print) | `nvspeed-print.c:148` | yes (`spec_main_nvspeed_print`) | `tests/test_print.c:43` (dormant) | vacuous; accepts success or failure |

### Types, globals, macros, config data

| Item | Location | Contract | Current test status |
|---|---|---|---|
| `nv_ts` | `nvspeed.c:21` | none | not asserted (tests may reset to 0 for speed) |
| `nv_temptospeed` | `nvspeed.c:61` | none | only indirectly via curves |
| `nv_ty` typedef | `nvspeed.c:63` | none | fields populated only in vacuous init test |
| `nv` | `nvspeed.c:68` | none | no allocation/free assertions |
| `nv_device_count` | `nvspeed.c:69` | none | not asserted |
| `nv_inited` | `nvspeed.c:70` | none | only assigned by tests |
| `nv_ret` | `nvspeed.c:71` | none | not asserted |
| `nv_quit` | `nvspeed.c:72` | none | handler tests only |
| `global_fd_temp` | `nvspeed.c:310` | none | never asserted |
| `global_temp_old_sz` | `nvspeed.c:312` | none | covered indirectly by `nv_temp_write` |
| `usage` | `nvspeed.c:572` | none | printed by help test but never compared |
| `nv_table_temptospeed_med` | `config.h:32` | none | integrity not asserted |
| `nv_table_temptospeed_high` | `config.h:157` | none | integrity not asserted |
| `table_len` | `nvspeed-print.c:8` | none | row count not asserted |
| `FAN_CURVE_MEDIUM` / `FAN_CURVE_HIGH` | `nvspeed-print.c:9-10` | none | fallback not asserted |
| `DBG` | `macros.h:7`, `:9` | none | DEBUG branch never tested |
| `ASSERT_FUNC` | `macros.h:13`, `:15` | none | not asserted |
| `DIE` | `macros.h:18` | none | never invoked by tests |
| `DIE_GRACEFUL` | `macros.h:26` | none | invoked by fatal tests but not verified |
| `HAS_BUILTIN` | `macros.h:33`, `:35`, `:37` | none | not asserted |
| `likely` / `unlikely` | `macros.h:41`-`:48` | none | used by production, never tested |
| `HAVE_NANOSLEEP` | `macros.h:52`, `:54` | none | not asserted |
| `HAS_ATTRIBUTE` | `macros.h:58`, `:60`, `:62` | none | not asserted |
| `LEN` | `macros.h:65` | none | not asserted |
| `S_LITERAL` | `macros.h:66` | none | used in mode setup, no assertion |
| `S_LEN` | `macros.h:67` | none | used in mode setup, no assertion |
| `ATTR_INLINE_` | `macros.h:70`-`:77` | none | not asserted |
| `ATTR_INLINE` | `macros.h:80`-`:85` | none | not asserted |

## 2. Gap analysis (positive / negative / edge)

- **Pure helpers**: `nv_step` has no positive (increase), negative (ramp-down
  floor), or edge (last=0, last<=STEPDOWN_MAX) tests. `c_utoa_lt3_p` lacks the
  10 and 999 boundaries that select the 2- and 3-digit branches.
- **NVML seam**: every NVML-backed path is untestable in the current tree, so
  `nv_nvmlDeviceGetTemperature`, `nv_init`, and `nv_mainloop` have no coverage of
  success, per-call failures, curve indexing, multi-fan application, skipped
  unchanged speeds, or max-temperature write.
- **Filesystem helpers**: `nv_temp_init` accepts failure codes as success;
  `nv_temp_write` lacks ftruncate-failure and 3-digit boundary cases;
  `nv_puts_len` lacks zero-length, `O_EXCL` collision, write-failure, and
  close-failure cases; `nv_mode_setup` lacks directory/lock/curve-content/chmod
  success and mkdir-failure cases; `nv_cleanup` lacks proof of fan-policy
  restore, `nvmlShutdown`, freeing, and file removal. `nv` is not nulled after
  `free()` in production — tests must expose this hazard without changing code.
- **Signals/process**: signal handlers are installed but never restored, so
  tests leak handler state. `nv_exit`, `--help`, and fatal NVML paths check only
  "some outcome happened", not exact exit code, stdout/stderr, or side effects.
- **Print utility**: dormant test file; `print_table` output is never compared;
  `find_curve` fallback/newline stripping/read/close/open errors are untested;
  `main` prints no verified output.
- **CLI**: `--medium`/`--high` selection, no-args default, extra-args behavior,
  and invalid-arg usage text are unverified. Extra args are silently ignored by
  production (`argc == 2` only) — tests should document that observed behavior.
- **Isolation**: tests use the real `/tmp/nvspeed`, `/dev/null`, and shared
  `/tmp/opencode` filenames and leave signal handlers installed.

## 3. Concrete test design

All test-only files live under `tests/`; all runtime artifacts live under
`/tmp/opencode/nvspeed-*` (never `/tmp/nvspeed`). Implemented test binaries:
`test` (daemon), `test_print` (utility), `test_notemp` (compile-time temperature
switch disabled).

### Harness

1. `tests/fake_nvml.h`: test-only NVML shim with minimal types/constants and
   static fake implementations of `nvmlInit`, `nvmlShutdown`,
   `nvmlDeviceGetCount`, `nvmlDeviceGetHandleByIndex`,
   `nvmlDeviceGetMinMaxFanSpeed`, `nvmlDeviceGetFanSpeed`,
   `nvmlDeviceGetNumFans`, `nvmlDeviceGetTemperature`,
   `nvmlDeviceGetTemperatureV`, `nvmlDeviceSetFanSpeed_v2`,
   `nvmlDeviceSetFanControlPolicy`, and `nvmlErrorString`. State records call
   counts/arguments, per-device temperature/fan count/last speed, and per-call
   failure injection; a temperature-read hook lets a test set `nv_quit` after a
   chosen iteration. Device handles encode indexes so fan restore can be
   attributed to a device.
2. In each daemon test TU: include `config.h`, then `#undef NVML_HEADER` and
   point it at `tests/fake_nvml.h`, `#undef NVSPEED_PATH` and point it at
   `/tmp/opencode/nvspeed-it`, then include `nvspeed.c` with `main` renamed.
   The `test_notemp` TU additionally forces `NVSPEED_PRINT_TEMP 0`.
3. In `tests/test_print.c`: retarget `NVSPEED_PATH` to
   `/tmp/opencode/nvspeed-print-it`, then include `nvspeed-print.c` with `main`
   renamed.
4. `tests/test.h` gains exact comparison helpers (`T_ASSERT_EQ`,
   `T_ASSERT_STR`, `T_ASSERT_MEM`) but keeps `T_ASSERT`/`T_RUN` semantics.
5. Test-only wrappers for `chmod`, `ftruncate`, `write`, and `close` are defined
   before including production code and activated by macros only while the
   production TU is included; wrappers delegate to saved real function pointers
   unless a failure is injected. These allow fatal/error-path tests without
   touching production code.
6. Fork helpers always use `_exit()` in children and flush stdout before
   forking, preventing duplicated buffered `ok:` lines. Stdout/stderr are
   captured into per-test files under `/tmp/opencode`; status assertions check
   `WIFEXITED`, exact `WEXITSTATUS`, and `WTERMSIG` where relevant.
7. Before/after each group: remove `/tmp/opencode/nvspeed-*` state, restore
   `SIGTERM`/`SIGINT`/`SIGHUP` dispositions saved before `nv_sig_setup`, reset
   fake NVML state, and reset globals (`nv`, `nv_inited`, `nv_ret`, `nv_quit`,
   `nv_temptospeed`, `nv_ts`, `global_temp_old_sz`).

### Pure helpers and macros

- `T01 nv_step`: direct calls for increase (33→80), equal speed, ramp-down
  above/at/below `STEPDOWN_MAX`, `last_speed <= STEPDOWN_MAX`, `last_speed == 0`,
  and exact floor `last - STEPDOWN_MAX`.
- `T02 c_utoa_lt3_p`: add 10 (`"10"`, end+2) and 999 (`"999"`, end+3), plus
  buffer guard bytes proving no NUL is written.
- `T03 macros`: assert `LEN`, `S_LEN`, `S_LITERAL`, `likely`/`unlikely` value
  preservation, `HAVE_NANOSLEEP`, `ASSERT_FUNC`, and contract-only compile checks
  that `DBG`, `DIE`, and `ATTR_INLINE_*` expand without changing values.

### NVML wrapper / init / fatal paths

- `T04 nv_nvmlDeviceGetTemperature`: fake V-API returns success; assert sensor
  type forwarded, `tmp.version` observed, `*temp` updated, and return value.
  Inject failure and assert error propagation.
- `T05 nv_init success`: two fake devices with fan counts 1/2; assert
  `nv_device_count`, per-device handles, `speed_last`, `num_fans`,
  `nv_inited == 1`, `nv_ret == NVML_SUCCESS`.
- `T06 nv_init failures`: fork per failure point (`nvmlInit`, `GetCount`,
  `GetHandleByIndex`, `MinMaxFanSpeed`, `GetFanSpeed`, `GetNumFans`, and
  `STEPDOWN_MAX > curve[0]`); assert `WIFEXITED`, status `EXIT_FAILURE`, stderr
  contains `nvspeed:` and no `ok:` reflush from child.
- `T07 nv_exit`: success and error variants assert exact exit status, stderr
  content, and cleanup side effects.

### Main loop (fake NVML, no GPU)

- `T08 immediate increase`: temp 60 (medium curve 52) from last 33 → speed 52;
  one fan-set call with fan 0.
- `T09 equal speed skip`: curve speed equals `speed_last` → zero fan-set calls.
- `T10 ramp-down`: last 80, curve 33 → 76 (one step); last 37 → 33; last 36 →
  33; last 4 → 33; last 0 → 33.
- `T11 curve indexing`: temps 0/52/59/82/119 map to medium 33/35/50/100/100;
  switch `nv_temptospeed` to high and check 45→36, 69→99.
- `T12 multi-fan`: one device with three fans → three `SetFanSpeed_v2` calls
  with fan indexes 0,1,2 and identical speed.
- `T13 max temp file`: two devices at 55 °C and 75 °C → `temp` file contains
  `"75000\n"`; unchanged max suppresses second write (call-count check via fake
  write wrapper); `global_fd_temp >= 0`, `global_temp_old_sz == 6`.
- `T14 fatal paths`: fake temperature error and fan-set error → child exits
  failure, stderr contains `nvspeed:`, no fan set after a failed read.
- `T15 immediate quit`: `nv_quit = 1` before call → no NVML reads, no writes.

### Filesystem / cleanup / mode setup

- `T16 nv_mode_setup success`: medium and high curve content (`"medium\n"`,
  `"high\n"`), lock file exists, curve mode 0644, chmod wrapper called with the
  curve path and 0644. Default curve with pre-created unknown curve file → no
  curve overwrite, chmod still applied.
- `T17 nv_mode_setup negatives`: pre-existing lock → `EXIT_FAILURE` with exact
  message; `NVSPEED_PATH` occupied by a regular file (mkdir failure) →
  `EXIT_FAILURE`; curve write failure and curve chmod failure → `EXIT_FAILURE`.
- `T18 nv_temp_init`: success mode 0644; forced open failure (missing parent)
  and forced chmod failure → exact exit status and stderr, no acceptance of
  exit codes 4/5/6.
- `T19 nv_temp_write`: 999 → `"999000\n"`; forced ftruncate failure → no fatal
  exit, `*old_temp_len` updated, written bytes still correct (documents unchecked
  ftruncate in production); forced pwrite failure → fatal exit.
- `T20 nv_puts_len`: len 0 creates empty file; `O_EXCL` collision → -1 and
  existing content unchanged; injected write failure → -1 and fd closed;
  injected close failure → -1.
- `T21 nv_cleanup`: with two initialized devices, assert fan-policy restore
  calls (per fan, correct policy), `nvmlShutdown` count, all runtime files
  removed and directory gone; assert `nv != NULL` after free (documented
  dangling-pointer hazard) then reset it in the test to avoid double free;
  no-init variant asserts no shutdown/no restore.

### CLI and signal integration

- `T22 main(nvspeed)`: `--medium`, `--high`, no args (with pre-created curve
  file so chmod succeeds), `--help`/invalid arg, extra args. Assert exact stdout
  message or usage text, `EXIT_FAILURE` for invalid/--help, curve pointer and
  curve file contents for valid cases, and that extra args are ignored.
- `T23 signal/lock integration`: fork child with fake NVML; child calls
  `nv_sig_setup` + `nv_mode_setup`, waits on `nv_quit` while checking lock file,
  then calls `nv_cleanup` and verifies restore call counts before `_exit(0)`.
  Parent polls for lock, sends `SIGTERM` and separately `SIGINT`, waits for
  `EXIT_SUCCESS`, and checks lock removal. Parent restores original handlers.
- `T24 temperature E2E (enabled)`: child drives `nv_mainloop` with two fake GPU
  temperatures, asserts `temp` is millidegree text, then exits through
  `nv_cleanup`; parent verifies file removal and directory cleanup.
- `T25 temperature E2E (disabled, `test_notemp`)`: same fake setup with
  `NVSPEED_PRINT_TEMP 0`; assert no `temp` file is created, no temp writes, and
  fan control still applies.

### Print utility

- `T26 print_table exact output`: 120-entry table identical to medium except
  indices 0/9/10/99/100 set to speeds 0/9/10/99/100. Capture stdout and assert
  121 lines plus a trailing newline; exact prefixed rows at those indices (`"  0c x 0%" + 97 dashes`,
  `"  9c " + 9 dashes + "x 9%" + 88 dashes`,
  `" 10c " + 10 dashes + "x 10%" + 86 dashes`,
  `" 99c " + 99 dashes + "x 99%"`,
  `"100c " + 100 dashes + "x 100%"`), and the exact axis footer
  `     0    5    10   15   20   25   30   35   40   45   50   55   60   65   70   75   80   85   90   95   100  `.
- `T27 find_curve`: `"medium\n"` → medium pointer, `"high\n"` → high pointer,
  `"unknown\n"` → default pointer, `"medium"` without newline → medium (newline
  stripping), empty file → default; missing file/read error/close error → child
  exits `EXIT_FAILURE` with exact stderr.
- `T28 main(nvspeed-print)`: with `"high\n"` curve file, stdout exactly equals
  the independently generated expected rendering of the high table; with no
  curve file, `EXIT_FAILURE` and empty stdout.

## 4. Integration and verification

- Makefile `test` target compiles/runs `test`, `test_print`, and `test_notemp`;
  `clean` removes all three binaries.
- `python3`-free verification commands: `make clean && make test`, `make`,
  `./test`, `./test_print`, `./test_notemp`, and explicit re-run of wired print
  tests through `make test`.
- All findings that cannot be fixed without production logic changes (e.g.
  unchecked `ftruncate`, dangling `nv` after `free`, ignored extra CLI args,
  `chmod` of absent default curve file) remain documented in the test names and
  `CHANGES.md`, not patched.

## 5. Deliverables checklist

- [x] Plan created before test edits.
- [x] Doxygen contracts for `macros.h`, `nv_ty`, and globals.
- [x] Tautological/vacuous assertions replaced by real checks.
- [x] Fake NVML seam and direct `nv_step`/`nv_mainloop` tests.
- [x] Print tests wired into `make test` with exact output checks.
- [x] E2E temp and signal/lock tests.
- [x] `make clean && make test`, `make`, wired print tests pass.
- [x] Final report with before/after rigorous counts, files, commands, gaps.

## 6. Results

- Before: 21 active tests (`tests/tests.c`), 3 dormant tests, 58 rigorous
  assertions (66 total minus 8 vacuous).
- After: 38 active tests across three binaries (`test`: 32, `test_print`: 5,
  `test_notemp`: 1), 194 rigorous assertions, 0 vacuous.
- `make clean && make test`: PASS; `make`: PASS; no compiler diagnostics.
