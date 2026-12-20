# SPEC-PLAN — nvspeed

## Scope

Planning only. No source comments or tests were modified before this plan was completed for all five projects.

## 1. Inventory

| # | Thing | Kind | File:Line | Current contract |
|---|---|---|---:|---|
| 1 | `nv_nvmlDeviceGetTemperature` | static function | `nvspeed.c:24-36` | None |
| 2 | `nv_mode_cleanup` | static function | `nvspeed.c:52-58` | None |
| 3 | `nv_cleanup` | static function | `nvspeed.c:61-77` | None |
| 4 | `nv_exit` | static function | `nvspeed.c:80-87` | None |
| 5 | `nv_sig_handler` | static function | `nvspeed.c:90-94` | None |
| 6 | `nv_sig_setup` | static function | `nvspeed.c:97-105` | None |
| 7 | `nv_init` | static function | `nvspeed.c:108-145` | None |
| 8 | `nv_step` | static function | `nvspeed.c:148-154` | None |
| 9 | `c_utoa_lt3_p` | static function | `nvspeed.c:162-177` | None |
| 10 | `nv_temp_init` | static function | `nvspeed.c:180-192` | None |
| 11 | `nv_temp_write` | static function | `nvspeed.c:195-211` | None |
| 12 | `nv_mainloop` | static function | `nvspeed.c:214-254` | None |
| 13 | `nv_puts_len` | static function | `nvspeed.c:257-270` | None |
| 14 | `nv_mode_setup` | static function | `nvspeed.c:273-299` | None |
| 15 | `main` | function | `nvspeed.c:309-329` | None |
| 16 | `print_table` | static function | `nvspeed-print.c:13-60` | None |
| 17 | `find_curve` | static function | `nvspeed-print.c:63-92` | None |
| 18 | `main` | function | `nvspeed-print.c:95-99` | None |

## 2. Analysis against required tags

Required tags: `@brief`, description, `@pre`, `@param` (one per real parameter), `@return` (non-void), `@post`, `@par Side Effects:`, `@par Threading and Reentrancy:`, `@note`, and a unique `@anchor spec_<name>`.

| # | Missing/Issues | Test gap |
|---|---|---|
| 1 | All required tags missing. | No unit test; NVML mock needed. |
| 2 | All required tags missing. | No unit test; filesystem effects. |
| 3 | All required tags missing. | No unit test; NVML/free/restore behavior. |
| 4 | All required tags missing; noreturn behavior must be explicit. | No unit test; exits process. |
| 5 | All required tags missing; signal-handler constraints. | No unit test. |
| 6 | All required tags missing. | No unit test. |
| 7 | All required tags missing. | No unit test; NVML init/device discovery. |
| 8 | All required tags missing. | No unit test; pure ramp-down logic, good unit target. |
| 9 | All required tags missing. | No unit test; pure formatting helper. |
| 10 | All required tags missing. | No unit test; file creation/chmod. |
| 11 | All required tags missing. | No unit test; pwrite/ftruncate behavior. |
| 12 | All required tags missing. | No unit test; main loop/integration. |
| 13 | All required tags missing. | No unit test; file write helper. |
| 14 | All required tags missing. | No unit test; lock/curve setup. |
| 15 | All required tags missing. | No integration/CLI test. |
| 16 | All required tags missing. | No unit test; output formatting. |
| 17 | All required tags missing. | No unit test; reads curve file. |
| 18 | All required tags missing. | No integration test. |

## 3. Drafted Doxygen specs

### 1) `nv_nvmlDeviceGetTemperature` (`nvspeed.c:24`)

```c
/**
 * @brief nv_nvmlDeviceGetTemperature: read a GPU temperature through the configured NVML API.
 *
 * Uses nvmlDeviceGetTemperatureV when USE_NVML_DEVICEGETTEMPERATUREV is enabled,
 * otherwise falls back to nvmlDeviceGetTemperature. On success it stores the
 * temperature in Celsius degrees in *temp.
 *
 * @pre device is a valid NVML device handle; temp is non-NULL and writable.
 * @param nvmlDevice_t device NVML device handle to query.
 * @param nvmlTemperatureSensors_t sensorType NVML temperature sensor selector.
 * @param unsigned int *temp Output location receiving the temperature in degrees C.
 *
 * @return nvmlReturn_t NVML_SUCCESS on success, or an NVML error code on failure.
 * @post On success, *temp contains the queried temperature; on failure, *temp may be
 *   unchanged or contain the value written by the NVML call.
 * @par Side Effects:
 *   Calls into NVML; no global state is modified by this wrapper.
 * @par Threading and Reentrancy:
 *   Thread safety depends on NVML; this wrapper keeps no static mutable state.
 *
 * @note The V-API path initializes an nvmlTemperature_t with version nvmlTemperature_v1.
 * @anchor spec_nv_nvmlDeviceGetTemperature
 */
```

### 2) `nv_mode_cleanup` (`nvspeed.c:52`)

```c
/**
 * @brief nv_mode_cleanup: remove nvspeed runtime files and directory.
 *
 * Unlinks the temp, curve, and lock files under NVSPEED_PATH and removes the
 * directory. Errors are intentionally ignored to make cleanup best-effort.
 *
 * @pre NVSPEED_PATH and file-name macros are valid C strings.
 *
 * @return void No value is returned.
 * @post Runtime files are removed when permitted by the filesystem; failures are ignored.
 * @par Side Effects:
 *   Performs unlink/rmdir filesystem operations.
 * @par Threading and Reentrancy:
 *   Not synchronized; safe only when no concurrent cleanup/setup uses the same paths.
 *
 * @note Best-effort cleanup used from normal and error-exit paths.
 * @anchor spec_nv_mode_cleanup
 */
```

### 3) `nv_cleanup` (`nvspeed.c:61`)

```c
/**
 * @brief nv_cleanup: restore NVML fan policy, shut down NVML, and release resources.
 *
 * Performs mode cleanup, restores automatic fan policy for discovered fans when
 * NVML was initialized, shuts down NVML, and frees the global device array.
 *
 * @pre Global NVML/device state is either uninitialized or initialized by nv_init/nv_mainloop.
 *
 * @return void No value is returned.
 * @post NVML is shut down if it was initialized; nv is freed; runtime files are best-effort removed.
 * @par Side Effects:
 *   Calls NVML restore/shutdown APIs, frees heap memory, writes warnings to stderr,
 *   and removes runtime files through nv_mode_cleanup.
 * @par Threading and Reentrancy:
 *   Not thread-safe; mutates global nv, nv_device_count, and nv_inited.
 *
 * @note Called from normal exit and nv_exit error paths.
 * @anchor spec_nv_cleanup
 */
```

### 4) `nv_exit` (`nvspeed.c:80`)

```c
/**
 * @brief nv_exit: report an NVML/error condition, clean up, and terminate the process.
 *
 * Prints errno information when set, prints the NVML error string for ret, runs
 * nv_cleanup, and exits with success for NVML_SUCCESS or failure otherwise.
 *
 * @pre ret is a valid nvmlReturn_t value.
 * @param nvmlReturn_t ret NVML status or NVML_SUCCESS for graceful success exit.
 *
 * @return void This function does not return.
 * @post Process has terminated via _Exit.
 * @par Side Effects:
 *   Writes diagnostics to stderr, performs cleanup side effects, and terminates process.
 * @par Threading and Reentrancy:
 *   Not reentrant; calls cleanup on global state and terminates the process.
 *
 * @note Uses _Exit to avoid running atexit handlers after a fatal NVML path.
 * @anchor spec_nv_exit
 */
```

### 5) `nv_sig_handler` (`nvspeed.c:90`)

```c
/**
 * @brief nv_sig_handler: record a termination signal for the main loop.
 *
 * Sets the volatile sig_atomic_t nv_quit flag so nv_mainloop exits on its next
 * iteration boundary.
 *
 * @pre Installed as a signal handler for process signals such as SIGTERM/SIGINT/SIGHUP.
 * @param int signum Signal number delivered by the kernel.
 *
 * @return void No value is returned.
 * @post nv_quit is set to 1.
 * @par Side Effects:
 *   Writes nv_quit.
 * @par Threading and Reentrancy:
 *   Async-signal-safe in intent; only writes a volatile sig_atomic_t and ignores signum.
 *
 * @note The handler does not perform cleanup directly.
 * @anchor spec_nv_sig_handler
 */
```

### 6) `nv_sig_setup` (`nvspeed.c:97`)

```c
/**
 * @brief nv_sig_setup: install signal handlers for graceful daemon shutdown.
 *
 * Registers nv_sig_handler for SIGTERM, SIGINT, and SIGHUP. On registration
 * failure it exits through DIE_GRACEFUL.
 *
 * @pre Global nv_ret contains the current NVML status for graceful failure reporting.
 *
 * @return void No value is returned on success.
 * @post On success, termination signals set nv_quit; on failure, process exits.
 * @par Side Effects:
 *   Installs signal handlers; may write diagnostics and terminate on failure.
 * @par Threading and Reentrancy:
 *   Should be called during single-threaded initialization before main loop.
 *
 * @note Uses DIE_GRACEFUL so NVML/runtime cleanup is attempted on failure.
 * @anchor spec_nv_sig_setup
 */
```

### 7) `nv_init` (`nvspeed.c:108`)

```c
/**
 * @brief nv_init: initialize NVML and discover controllable GPU fan devices.
 *
 * Sets up signals, initializes NVML, queries device count, allocates the global
 * device array, and populates per-device handles, fan counts, and last speeds.
 *
 * @pre Process has permission to access NVML; global state is uninitialized.
 *
 * @return int Returns 0 on success; fatal NVML/setup failures terminate via DIE_GRACEFUL.
 * @post On success, nv_inited is set, nv contains nv_device_count entries, and fan metadata is cached.
 * @par Side Effects:
 *   Installs signal handlers, calls NVML APIs, allocates heap memory, writes debug/errors.
 * @par Threading and Reentrancy:
 *   Not thread-safe; initializes global nv state.
 *
 * @note Validates STEPDOWN_MAX against the active curve minimum to avoid unsigned underflow.
 * @anchor spec_nv_init
 */
```

### 8) `nv_step` (`nvspeed.c:148`)

```c
/**
 * @brief nv_step: compute the next fan speed with a bounded ramp-down.
 *
 * Limits speed decreases to STEPDOWN_MAX per update while allowing immediate
 * increases to the requested speed.
 *
 * @pre speed and last_speed are fan percentages in the expected 0-100 range.
 * @param unsigned int speed Requested target speed from the fan curve.
 * @param unsigned int last_speed Previously applied fan speed.
 *
 * @return unsigned int The speed to apply for this update.
 * @post Return value is >= requested ramp-down floor and never increases above speed.
 * @par Side Effects:
 *   None.
 * @par Threading and Reentrancy:
 *   Pure function; thread-safe and reentrant.
 *
 * @note Prevents abrupt fan slowdowns that could cause temperature spikes.
 * @anchor spec_nv_step
 */
```

### 9) `c_utoa_lt3_p` (`nvspeed.c:162`)

```c
/**
 * @brief c_utoa_lt3_p: format an unsigned integer < 1000 into a character buffer.
 *
 * Writes decimal ASCII digits for num into buf without NUL termination and
 * returns a pointer to the byte after the last written digit.
 *
 * @pre buf points to at least 3 writable bytes; num is expected to be <= 999.
 * @param unsigned int num Value to format.
 * @param char *buf Destination buffer for decimal digits.
 *
 * @return char * Pointer one past the last digit written.
 * @post buf contains the decimal representation of num; no NUL terminator is written.
 * @par Side Effects:
 *   Writes to caller-provided buffer.
 * @par Threading and Reentrancy:
 *   Reentrant; no shared mutable state.
 *
 * @note Specialized for small temperature/fan values to avoid printf overhead.
 * @anchor spec_c_utoa_lt3_p
 */
```

### 10) `nv_temp_init` (`nvspeed.c:180`)

```c
/**
 * @brief nv_temp_init: create and permission the GPU temperature output file.
 *
 * Opens/creates NVSPEED_PATH/NVSPEED_FILE_TEMP for writing and sets it readable
 * by user/group/other and writable by user.
 *
 * @pre NVSPEED_PATH exists or can be used by caller setup; NVSPEED_PRINT_TEMP feature enabled.
 *
 * @return int File descriptor on success; fatal errors terminate via DIE_GRACEFUL.
 * @post On success, temperature file exists with mode 0644 and an open writable fd is returned.
 * @par Side Effects:
 *   Creates/opens file, changes file mode, may write diagnostics and terminate.
 * @par Threading and Reentrancy:
 *   Not thread-safe with concurrent setup/cleanup of same path.
 *
 * @note Returned fd is used by nv_temp_write; caller lifecycle is process lifetime.
 * @anchor spec_nv_temp_init
 */
```

### 11) `nv_temp_write` (`nvspeed.c:195`)

```c
/**
 * @brief nv_temp_write: write GPU temperature to the temp file in millidegrees.
 *
 * Formats temp as decimal, appends "000\n" to mimic hwmon millidegrees, truncates
 * the file when output length changes, and writes with pwrite at offset 0.
 *
 * @pre fd is an open writable descriptor; old_temp_len points to writable storage.
 * @param int fd File descriptor for the temperature file.
 * @param unsigned int temp Temperature in degrees Celsius.
 * @param unsigned int *old_temp_len In/out previous byte length written.
 *
 * @return int Returns 0 on success; fatal write/truncate errors terminate via DIE_GRACEFUL.
 * @post On success, file contains "<temp>000\n" and *old_temp_len matches written size.
 * @par Side Effects:
 *   Calls ftruncate and pwrite on the filesystem descriptor.
 * @par Threading and Reentrancy:
 *   Not thread-safe for concurrent writes to same fd/old_temp_len.
 *
 * @note Uses pwrite to avoid moving file offset.
 * @anchor spec_nv_temp_write
 */
```

### 12) `nv_mainloop` (`nvspeed.c:214`)

```c
/**
 * @brief nv_mainloop: periodically read GPU temperatures and apply fan speeds.
 *
 * Initializes optional temp output, then loops until nv_quit is set: reads each
 * GPU temperature, computes target speed from nv_temptospeed, applies nv_step,
 * updates fan speeds when changed, optionally writes max temp, and sleeps INTERVAL.
 *
 * @pre nv_init succeeded; nv, nv_device_count, and nv_temptospeed are valid.
 *
 * @return void No value is returned.
 * @post Returns after nv_quit becomes set; fans retain last applied speeds until cleanup restores policy.
 * @par Side Effects:
 *   Calls NVML get/set APIs, nanosleep, optional file writes, debug logging, and may terminate on NVML failure.
 * @par Threading and Reentrancy:
 *   Not thread-safe; mutates global device state and uses global signal flag.
 *
 * @note The loop is the daemon's steady-state control path.
 * @anchor spec_nv_mainloop
 */
```

### 13) `nv_puts_len` (`nvspeed.c:257`)

```c
/**
 * @brief nv_puts_len: write a fixed-length buffer to a named file.
 *
 * Opens filename with O_WRONLY|oflag, writes len bytes from buf, and closes fd.
 *
 * @pre filename is a valid path; buf points to at least len readable bytes.
 * @param const char *filename Target filesystem path.
 * @param int oflag Additional open flags (e.g., O_CREAT|O_EXCL).
 * @param const char *buf Bytes to write.
 * @param unsigned int len Number of bytes to write.
 *
 * @return int Returns 0 on success, -1 on open/write/close failure.
 * @post On success, len bytes have been written; on failure, file state is unspecified.
 * @par Side Effects:
 *   Performs open/write/close filesystem operations; sets errno on failure.
 * @par Threading and Reentrancy:
 *   Reentrant with respect to global state, but not atomic with concurrent file users.
 *
 * @note Used for lock and curve files during mode setup.
 * @anchor spec_nv_puts_len
 */
```

### 14) `nv_mode_setup` (`nvspeed.c:273`)

```c
/**
 * @brief nv_mode_setup: create runtime directory, lock file, and curve metadata.
 *
 * Ensures NVSPEED_PATH exists, creates an exclusive lock file, writes the active
 * curve name when medium/high is selected, and chmods the curve file.
 *
 * @pre nv_temptospeed points to default/medium/high curve table.
 *
 * @return void No value is returned on success.
 * @post On success, runtime directory/lock/curve metadata exist; on failure, process exits.
 * @par Side Effects:
 *   Creates directory/files, writes files, changes permissions, prints errors, may exit.
 * @par Threading and Reentrancy:
 *   Not thread-safe; intended for single-instance startup.
 *
 * @note The exclusive lock file prevents multiple nvspeed instances.
 * @anchor spec_nv_mode_setup
 */
```

### 15) `main` (`nvspeed.c:309`)

```c
/**
 * @brief main: parse CLI arguments, initialize nvspeed, and run the daemon loop.
 *
 * Accepts optional --medium/--high to select fan curve, sets up runtime files,
 * initializes NVML, runs nv_mainloop, and cleans up before exiting.
 *
 * @pre argc/argv are a valid C program argument vector.
 * @param int argc Argument count.
 * @param char **argv Argument vector.
 *
 * @return int EXIT_SUCCESS on normal shutdown; exits/fails on invalid args or init errors.
 * @post On normal return, NVML and runtime resources have been cleaned up.
 * @par Side Effects:
 *   Parses CLI, writes stdout/stderr, creates runtime files, initializes NVML, controls fans.
 * @par Threading and Reentrancy:
 *   Program entry point; not reentrant.
 *
 * @note Invalid arguments print usage to stderr and exit with failure.
 * @anchor spec_main_nvspeed
 */
```

### 16) `print_table` (`nvspeed-print.c:13`)

```c
/**
 * @brief print_table: render a fan curve table as ASCII to stdout.
 *
 * Prints rows for temperatures 0..table_len-1 with fan speed markers and a
 * percentage axis footer.
 *
 * @pre table points to at least table_len readable unsigned char entries.
 * @param const unsigned char *table Fan curve table indexed by temperature.
 *
 * @return void No value is returned.
 * @post Curve visualization has been written to stdout.
 * @par Side Effects:
 *   Writes formatted output to stdout.
 * @par Threading and Reentrancy:
 *   Reentrant if stdout is synchronized externally; reads only input table.
 *
 * @note Output format is intended for human inspection/debugging.
 * @anchor spec_print_table_nvspeed_print
 */
```

### 17) `find_curve` (`nvspeed-print.c:63`)

```c
/**
 * @brief find_curve: determine the active fan curve from the runtime curve file.
 *
 * Reads NVSPEED_PATH/NVSPEED_FILE_CURVE, strips a trailing newline, and returns
 * the matching curve table pointer; defaults to FAN_CURVE_DEFAULT.
 *
 * @pre Runtime curve file exists and is readable when daemon is running.
 *
 * @return const unsigned char * Pointer to the selected static fan curve table.
 * @post On success, returns a valid curve table pointer; on read/open/close error, process exits.
 * @par Side Effects:
 *   Opens/reads/closes curve file; writes errors to stderr; may exit on failure.
 * @par Threading and Reentrancy:
 *   Reentrant aside from filesystem/process-global errno; returns pointer to static table.
 *
 * @note Unknown curve names fall back to FAN_CURVE_DEFAULT.
 * @anchor spec_find_curve_nvspeed_print
 */
```

### 18) `main` (`nvspeed-print.c:95`)

```c
/**
 * @brief main: print the currently active nvspeed fan curve.
 *
 * Resolves the active curve with find_curve and renders it with print_table.
 *
 * @pre No arguments required; runtime curve file should be present.
 *
 * @return int Returns 0 on success.
 * @post Active curve table has been printed to stdout, or process exited on curve read failure.
 * @par Side Effects:
 *   Reads runtime curve file and writes table to stdout/stderr.
 * @par Threading and Reentrancy:
 *   Program entry point; not reentrant.
 *
 * @note Depends on nvspeed daemon having created the curve file.
 * @anchor spec_main_nvspeed_print
 */
```
