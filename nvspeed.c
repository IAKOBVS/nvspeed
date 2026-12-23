/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 James Tirta Halim <tirtajames45 at gmail dot com> */

/* TODO: use graphs to generate fan speed */
#include "config.h"

#include NVML_HEADER
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <sys/file.h>
#include <sys/stat.h>

#include "macros.h"

#if NVSPEED_TEMP_BFS && NVSPEED_PRINT_TEMP
#	error "enable only one of NVSPEED_TEMP_BFS and NVSPEED_PRINT_TEMP"
#endif

#if NVSPEED_TEMP_BFS
#	include "binaryfs.h"
#endif

/**
 * @brief Sleep interval between fan-control loop iterations.
 *
 * Holds INTERVAL seconds and zero nanoseconds; tests may shorten it to avoid
 * real delays while driving nv_mainloop with fake NVML data.
 *
 * @pre INTERVAL is a non-negative compile-time constant.
 * @return void A variable has no return value.
 * @post Initialized to INTERVAL seconds at program start.
 * @par Side Effects:
 *   Read by nanosleep in nv_mainloop; no other global is modified.
 * @par Threading and Reentrancy:
 *   Not synchronized; intended for single-threaded daemon initialization.
 *
 * @note Tests reset this value to zero before invoking nv_mainloop.
 * @anchor spec_global_nv_ts
 */
static struct timespec nv_ts = { .tv_sec = INTERVAL, .tv_nsec = 0 };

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
static nvmlReturn_t
nv_nvmlDeviceGetTemperature(nvmlDevice_t device, nvmlTemperatureSensors_t sensorType, unsigned int *temp)
{
	NVSPEED_ASSERT(device != NULL);
	NVSPEED_ASSERT(temp != NULL);
#if USE_NVML_DEVICEGETTEMPERATUREV
	nvmlTemperature_t tmp;
	tmp.sensorType = sensorType;
	tmp.version = nvmlTemperature_v1;
	const nvmlReturn_t ret = nvmlDeviceGetTemperatureV(device, &tmp);
	/* NVML reports Celsius as a signed int; a negative reading is invalid. */
	*temp = tmp.temperature < 0 ? 0 : (unsigned int)tmp.temperature;
	return ret;
#else
	return nvmlDeviceGetTemperature(device, sensorType, temp);
#endif
}

/**
 * @brief Active temperature-to-fan-speed curve.
 *
 * Points at the medium, high, or default curve selected by CLI parsing.
 *
 * @pre The pointed-to table has at least 120 entries indexed by temperature.
 * @return void A variable has no return value.
 * @post Points to FAN_CURVE_DEFAULT until main selects another curve.
 * @par Side Effects:
 *   Read by nv_mainloop to compute fan speeds; no side effects on its own.
 * @par Threading and Reentrancy:
 *   Not synchronized; assigned during single-threaded startup.
 *
 * @note Tests may reassign it to a local table to exercise curve validation.
 * @anchor spec_global_nv_temptospeed
 */
static const unsigned char *nv_temptospeed = FAN_CURVE_DEFAULT;
/* All fan curve tables are indexed by temperature in whole degrees Celsius
 * and must have the same length as the medium table. */
#define NVSPEED_CURVE_LEN LEN(nv_table_temptospeed_med)
typedef char nv_curve_len_high_must_match_medium[
	LEN(nv_table_temptospeed_high) == NVSPEED_CURVE_LEN ? 1 : -1];
typedef char nv_curve_len_default_must_match_medium[
	LEN(FAN_CURVE_DEFAULT) == NVSPEED_CURVE_LEN ? 1 : -1];
/* Global variables */
/**
 * @brief Per-GPU fan control state discovered by nv_init.
 *
 * @pre device is a valid NVML handle; speed_last is a fan percentage in 0-100.
 * @return void A type has no return value.
 * @post Initialized objects hold a device handle, fan count, and last applied speed.
 * @par Side Effects:
 *   None; plain data type.
 * @par Threading and Reentrancy:
 *   No synchronization is provided; mutated by nv_init and nv_mainloop.
 *
 * @note num_fans selects how many SetFanSpeed_v2 calls nv_mainloop makes.
 * @anchor spec_type_nv_ty
 */
typedef struct {
	nvmlDevice_t device;
	unsigned int num_fans;
	unsigned int speed_last;
	unsigned int speed_min;
	unsigned int speed_max;
} nv_ty;
/**
 * @brief Heap array of per-GPU fan state.
 *
 * @pre Allocated by nv_init with nv_device_count entries when initialized.
 * @return void A variable has no return value.
 * @post Freed and set to NULL by nv_cleanup.
 * @par Side Effects:
 *   Read and written by nv_init, nv_mainloop, and nv_cleanup.
 * @par Threading and Reentrancy:
 *   Not synchronized; single-threaded daemon ownership.
 *
 * @note nv_cleanup leaves the pointer NULL, so a second cleanup cannot double free.
 * @anchor spec_global_nv
 */
static nv_ty *nv;
/**
 * @brief Number of NVML devices discovered during initialization.
 *
 * @pre Set only by nvmlDeviceGetCount in nv_init.
 * @return void A variable has no return value.
 * @post Bounds the device loops in nv_init, nv_mainloop, and nv_cleanup.
 * @par Side Effects:
 *   Read by control loops; no side effects on its own.
 * @par Threading and Reentrancy:
 *   Not synchronized; single-threaded daemon ownership.
 *
 * @note Tests set this directly when driving fake devices.
 * @anchor spec_global_nv_device_count
 */
static unsigned int nv_device_count;
/**
 * @brief Whether nvmlInit succeeded and cleanup must restore NVML state.
 *
 * @pre Set after a successful nvmlInit call in nv_init.
 * @return void A variable has no return value.
 * @post Initialized to zero; nv_cleanup skips NVML restore/shutdown when zero.
 * @par Side Effects:
 *   Read by nv_cleanup to guard NVML calls.
 * @par Threading and Reentrancy:
 *   Not synchronized; single-threaded daemon ownership.
 *
 * @note Tests reset it after cleanup assertions to preserve isolation.
 * @anchor spec_global_nv_inited
 */
static int nv_inited;
/**
 * @brief Last NVML status observed by initialization, loop, or error paths.
 *
 * @pre Starts as NVML_SUCCESS; updated before fatal checks.
 * @return void A variable has no return value.
 * @post Fatal paths pass it to DIE_GRACEFUL/nv_exit for diagnostics.
 * @par Side Effects:
 *   Read by DIE_GRACEFUL paths and by nv_exit.
 * @par Threading and Reentrancy:
 *   Not synchronized; mutated by the single-threaded daemon.
 *
 * @note Tests inject errors by assigning fake NVML return values here.
 * @anchor spec_global_nv_ret
 */
static nvmlReturn_t nv_ret = NVML_SUCCESS;
/**
 * @brief Signal flag requesting main-loop shutdown.
 *
 * @pre Written only by nv_sig_handler and reset by tests before startup.
 * @return void A variable has no return value.
 * @post Nonzero causes nv_mainloop to stop at its next iteration boundary.
 * @par Side Effects:
 *   Asynchronous signal writes are visible to the control loop.
 * @par Threading and Reentrancy:
 *   Declared volatile sig_atomic_t for safe signal-handler access.
 *
 * @note No cleanup is performed in the handler itself.
 * @anchor spec_global_nv_quit
 */
static volatile sig_atomic_t nv_quit;
static int nv_fd_lock = -1;

#if NVSPEED_TEMP_BFS
/**
 * @brief binaryfs writer handle for the shared GPU temperature counter.
 *
 * @pre Opened by nv_mainloop with bfs_writer_open before the control loop.
 * @return void A variable has no return value.
 * @post Holds the mmap'd counter (whole degrees Celsius); closed by nv_cleanup.
 * @par Side Effects:
 *   Written through by nv_temp_bfs_write.
 * @par Threading and Reentrancy:
 *   Not synchronized; owned by the single control loop.
 *
 * @note Compiled out when NVSPEED_TEMP_BFS is 0.
 * @anchor spec_global_global_bfs_temp
 */
static bfs_writer_ty global_bfs_temp;
#elif NVSPEED_PRINT_TEMP
/**
 * @brief Open descriptor for the millidegree temperature output file.
 *
 * @pre Set by nv_temp_init when NVSPEED_PRINT_TEMP is enabled.
 * @return void A variable has no return value.
 * @post Remains open for the process lifetime; nv_cleanup removes the path.
 * @par Side Effects:
 *   Written through by nv_temp_write with pwrite at offset zero.
 * @par Threading and Reentrancy:
 *   Not synchronized; owned by the single control loop.
 *
 * @note Compiled out when NVSPEED_PRINT_TEMP is 0.
 * @anchor spec_global_global_fd_temp
 */
static int global_fd_temp = -1;
/**
 * @brief Byte length of the last temperature text written to the file.
 *
 * @pre Updated only by nv_temp_write.
 * @return void A variable has no return value.
 * @post Equals the length of "<temp>000\\n" after a successful write.
 * @par Side Effects:
 *   Compared against the new length to decide whether to ftruncate.
 * @par Threading and Reentrancy:
 *   Not synchronized; owned by the single control loop.
 *
 * @note Tests reset it between temperature-write cases.
 * @anchor spec_global_global_temp_old_sz
 */
static unsigned int global_temp_old_sz = 0;
#endif

/**
 * @brief nv_mode_cleanup: remove nvspeed runtime files and directory.
 *
 * Unlinks the legacy text temp counter and the curve file under NVSPEED_PATH
 * and tries to remove the directory. The binaryfs counter and the lock file
 * are deliberately kept.
 *
 * The binaryfs counter must persist across restarts: readers hold an fd that
 * pins the mapped inode, so unlinking never detaches them - it only splits
 * them from readers that later map a fresh inode whose seq restarts. Keeping
 * the path names one identity for every process; a dead writer is detected
 * through the unchanged seq, not by the path disappearing. The writer still
 * recovers an empty or legacy-text counter at that path, so a corrupt file
 * from an older backend does not block a restart.
 *
 * The lock file is kept for the same identity reason: unlinking it lets a
 * second instance lock a fresh inode while another still holds the old one.
 *
 * The legacy text temp is still unlinked because it is read by path (no fd is
 * pinned between reads) and its absence is what tells those readers there is
 * no temperature; the curve file is per-run metadata rewritten at startup.
 * Errors are intentionally ignored to make cleanup best-effort.
 *
 * @pre NVSPEED_PATH and file-name macros are valid C strings.
 *
 * @return void No value is returned.
 * @post The counter and lock file persist; other runtime files are removed when permitted by the filesystem; failures are ignored.
 * @par Side Effects:
 *   Performs unlink/rmdir filesystem operations.
 * @par Threading and Reentrancy:
 *   Not synchronized; safe only when no concurrent cleanup/setup uses the same paths.
 *
 * @note Best-effort cleanup used from normal and error-exit paths.
 * @anchor spec_nv_mode_cleanup
 */
static void
nv_mode_cleanup(void)
{
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	/* Keep the binaryfs counter: readers pin its inode, and a new inode would
	 * restart seq. Its path is the shared identity across restarts. */
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	/* Keep the lock file: removing it would let two instances lock different
	 * inodes. flock is released by closing the descriptor (or process exit). */
	if (nv_fd_lock >= 0) {
		(void)close(nv_fd_lock);
		nv_fd_lock = -1;
	}
	(void)rmdir(NVSPEED_PATH);
}

/**
 * @brief nv_cleanup: restore NVML fan policy, shut down NVML, and release resources.
 *
 * Restores automatic fan policy for discovered fans when NVML was
 * initialized, shuts down NVML, performs mode cleanup, and frees the global
 * device array. The runtime files and single-instance lock are released last.
 *
 * @pre Global NVML/device state is either uninitialized or initialized by nv_init/nv_mainloop.
 *
 * @return void No value is returned.
 * @post NVML is shut down if it was initialized; nv is freed and set to NULL; the binaryfs counter persists and other runtime files are best-effort removed.
 * @par Side Effects:
 *   Calls NVML restore/shutdown APIs, frees heap memory, writes warnings to stderr,
 *   and removes runtime files through nv_mode_cleanup.
 * @par Threading and Reentrancy:
 *   Not thread-safe; mutates global nv, nv_device_count, and nv_inited.
 *
 * @note Called from normal exit and nv_exit error paths.
 * @anchor spec_nv_cleanup
 */
static void
nv_cleanup(void)
{
#if NVSPEED_TEMP_BFS
	bfs_writer_close(&global_bfs_temp);
#elif NVSPEED_PRINT_TEMP
	if (global_fd_temp >= 0) {
		close(global_fd_temp);
		global_fd_temp = -1;
	}
	global_temp_old_sz = 0;
#endif
	if (nv_inited) {
		if (nv) {
			/* Restore fan control policy. */
			for (unsigned int i = 0; i < nv_device_count; ++i)
				for (unsigned int j = 0; j < nv[i].num_fans; ++j) {
					nv_ret = nvmlDeviceSetFanControlPolicy(nv[i].device, j, NVML_FAN_POLICY_TEMPERATURE_CONTINOUS_SW);
					if (unlikely(nv_ret != NVML_SUCCESS))
						fprintf(stderr, "nvspeed: failed to restore fan policy for GPU%u fan%u: %s\n", i, j, nvmlErrorString(nv_ret));
				}
		}
		nvmlShutdown();
		nv_inited = 0;
	}
	/* Release the runtime files and the single-instance lock last: a second
	 * instance must not start while this one is still resetting the fans. */
	nv_mode_cleanup();
	free(nv);
	nv = NULL;
	nv_device_count = 0;
	NVSPEED_ASSERT(nv == NULL);
	NVSPEED_ASSERT(nv_device_count == 0);
}

/**
 * @brief nv_exit: report an NVML/error condition, clean up, and terminate the process.
 *
 * Prints errno information when err is non-zero, prints the NVML error string
 * for ret, runs nv_cleanup, and exits with failure. ret is only used for
 * diagnostics: every caller reaches this function from an error path, so the
 * process never exits successfully here.
 *
 * @pre ret is a valid nvmlReturn_t value.
 * @param nvmlReturn_t ret NVML status reported in the diagnostic message.
 * @param int err Errno captured immediately after the failing operation, or 0
 *   when the failure has only an NVML status.
 *
 * @return void This function does not return.
 * @post Process has terminated via _Exit.
 * @par Side Effects:
 *   Writes diagnostics to stderr, performs cleanup side effects, and terminates process.
 * @par Threading and Reentrancy:
 *   Not reentrant; calls cleanup on global state and terminates the process.
 *
 * @note Uses _Exit to avoid running atexit handlers after a fatal NVML path.
 * @note Never reads errno implicitly: successful library calls may leave it
 *   set, so callers pass the errno of the operation that actually failed.
 * @anchor spec_nv_exit
 */
static void
nv_exit(nvmlReturn_t ret, int err)
{
	if (err) {
		errno = err;
		perror("nvspeed");
	}
	fprintf(stderr, "nvspeed: %s\n", nvmlErrorString(ret));
	nv_cleanup();
	_Exit(EXIT_FAILURE);
}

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
static void
nv_sig_handler(int signum)
{
	nv_quit = 1;
	(void)signum;
}

/**
 * @brief nv_sig_setup: install signal handlers for graceful daemon shutdown.
 *
 * Registers nv_sig_handler for SIGTERM, SIGINT, SIGHUP, and SIGQUIT with
 * sigaction, and ignores SIGPIPE so a closed reader cannot kill the daemon.
 * On registration failure it exits through DIE_GRACEFUL.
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
static void
nv_sig_setup(void)
{
	struct sigaction sa;

	memset(&sa, 0, sizeof sa);
	sigemptyset(&sa.sa_mask);
	sa.sa_handler = nv_sig_handler;
	if (unlikely(sigaction(SIGTERM, &sa, NULL) == -1))
		DIE_ERRNO(nv_ret, errno);
	if (unlikely(sigaction(SIGINT, &sa, NULL) == -1))
		DIE_ERRNO(nv_ret, errno);
	if (unlikely(sigaction(SIGHUP, &sa, NULL) == -1))
		DIE_ERRNO(nv_ret, errno);
	if (unlikely(sigaction(SIGQUIT, &sa, NULL) == -1))
		DIE_ERRNO(nv_ret, errno);
	sa.sa_handler = SIG_IGN;
	if (unlikely(sigaction(SIGPIPE, &sa, NULL) == -1))
		DIE_ERRNO(nv_ret, errno);
}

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
static int
nv_init(void)
{
	NVSPEED_ASSERT(nv == NULL);
	NVSPEED_ASSERT(nv_temptospeed != NULL);
	nv_sig_setup();
	nv_ret = nvmlInit();
	if (nv_ret != NVML_SUCCESS)
		DIE_GRACEFUL(nv_ret);
	nv_inited = 1;
	NVSPEED_ASSERT(nv_inited == 1);
	nv_ret = nvmlDeviceGetCount(&nv_device_count);
	if (nv_ret != NVML_SUCCESS)
		DIE_GRACEFUL(nv_ret);
	nv = calloc(nv_device_count, sizeof(*nv));
	/* calloc(0, n) may legally return NULL: no devices is not an error. */
	if (nv == NULL && nv_device_count != 0)
		DIE_GRACEFUL(nv_ret);
	NVSPEED_ASSERT(nv != NULL || nv_device_count == 0);
	NVSPEED_ASSERT(NVSPEED_CURVE_LEN > 0);
	unsigned int curve_min = nv_temptospeed[0];
	for (unsigned int j = 0; j < NVSPEED_CURVE_LEN; ++j) {
		NVSPEED_ASSERT(j < NVSPEED_CURVE_LEN);
		if (nv_temptospeed[j] < curve_min)
			curve_min = nv_temptospeed[j];
	}
	for (unsigned int i = 0; i < nv_device_count; ++i) {
		NVSPEED_ASSERT(i < nv_device_count);
		nv_ret = nvmlDeviceGetHandleByIndex(i, &nv[i].device);
		if (nv_ret != NVML_SUCCESS)
			DIE_GRACEFUL(nv_ret);
		NVSPEED_ASSERT(nv[i].device != NULL);
		unsigned int min;
		unsigned int max;
		nv_ret = nvmlDeviceGetMinMaxFanSpeed(nv[i].device, &min, &max);
		if (nv_ret == NVML_ERROR_NOT_SUPPORTED) {
			DBG(fprintf(stderr, "GPU%u has no fan control, skipping.\n", i));
			continue;
		}
		if (nv_ret != NVML_SUCCESS)
			DIE_GRACEFUL(nv_ret);
		NVSPEED_ASSERT(min <= max);
		nv[i].speed_min = min;
		nv[i].speed_max = max;
		DBG(fprintf(stderr, "Min speed for GPU%d: %d\n", i, min));
		DBG(fprintf(stderr, "Max speed for GPU%d: %d\n", i, max));
		nv_ret = nvmlDeviceGetFanSpeed(nv[i].device, &(nv[i].speed_last));
		if (nv_ret == NVML_ERROR_NOT_SUPPORTED) {
			DBG(fprintf(stderr, "GPU%u has no fan speed, skipping.\n", i));
			continue;
		}
		if (nv_ret != NVML_SUCCESS)
			DIE_GRACEFUL(nv_ret);
		NVSPEED_ASSERT(nv[i].speed_last <= 100);
		/* Avoid underflow: the lowest speed ever commanded is the
		 * larger of the curve minimum and the fan's hardware minimum. */
		unsigned int speed_floor = curve_min > nv[i].speed_min ? curve_min : nv[i].speed_min;
		unsigned int stepdown_max = STEPDOWN_MAX;
		if (unlikely(stepdown_max > speed_floor)) {
			fprintf(stderr, "STEPDOWN_MAX (%d) is greater than the minimum fan speed (%d).\n", stepdown_max, speed_floor);
			DIE_GRACEFUL(nv_ret);
		}
		nv_ret = nvmlDeviceGetNumFans(nv[i].device, &nv[i].num_fans);
		if (nv_ret == NVML_ERROR_NOT_SUPPORTED) {
			DBG(fprintf(stderr, "GPU%u reports no fans, skipping.\n", i));
			nv[i].num_fans = 0;
			continue;
		}
		if (nv_ret != NVML_SUCCESS)
			DIE_GRACEFUL(nv_ret);
	}
	NVSPEED_ASSERT(nv != NULL || nv_device_count == 0);
	return 0;
}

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
static ATTR_INLINE unsigned int
nv_step(unsigned int speed, unsigned int last_speed)
{
	/* Ramp down slower, STEPDOWN_MAX per update at maximum.
	 * STEPDOWN_MAX == 0 means "no limit", not "never ramp down". */
	unsigned int low = STEPDOWN_MAX == 0
	                   ? 0
	                   : (last_speed > STEPDOWN_MAX ? last_speed - STEPDOWN_MAX : 0);
	unsigned int next = (speed > low) ? speed : low;
	NVSPEED_ASSERT(low <= last_speed);
	NVSPEED_ASSERT(next >= speed);
	NVSPEED_ASSERT(next >= low);
	NVSPEED_ASSERT(next == speed || next == low);
	return next;
}

#if NVSPEED_PRINT_TEMP
/* Not nul-terminated */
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
static ATTR_INLINE char *
c_utoa_lt3_p(unsigned int num, char *buf)
{
	NVSPEED_ASSERT(buf != NULL);
	NVSPEED_ASSERT(num <= 999);
	if (likely((unsigned int)(num - 10) < 90)) {
		NVSPEED_ASSERT(num >= 10 && num <= 99);
		*(buf + 0) = (num / 10) + '0';
		*(buf + 1) = (num % 10) + '0';
		return buf + 2;
	}
	if (num > 99) {
		NVSPEED_ASSERT(num >= 100 && num <= 999);
		*(buf + 0) = (num / 100) + '0';
		*(buf + 1) = ((num / 10) % 10) + '0';
		*(buf + 2) = (num % 10) + '0';
		return buf + 3;
	}
	NVSPEED_ASSERT(num < 10);
	*(buf + 0) = num + '0';
	return buf + 1;
}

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
static int
nv_temp_init(void)
{
	int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, O_CREAT | O_WRONLY | O_NOFOLLOW | O_CLOEXEC,
	              S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH);
	NVSPEED_ASSERT(fd >= -1);
	if (unlikely(fd < 0))
		DIE_ERRNO(nv_ret, errno);
	NVSPEED_ASSERT(fd >= 0);
	if (unlikely(fchmod(fd, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH) == -1)) {
		int err = errno;
		fprintf(stderr, "nvspeed: can't chmod %s.\n", NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
		DIE_ERRNO(nv_ret, err);
	}
	return fd;
}

/**
 * @brief nv_temp_write: write GPU temperature to the temp file in millidegrees.
 *
 * Formats temp as decimal, appends "000\n" to mimic hwmon millidegrees, truncates
 * the file when output length changes, and writes the whole buffer with pwrite
 * starting at offset 0, retrying short writes.
 *
 * @pre fd is an open writable descriptor; old_temp_len points to writable storage.
 * @param int fd File descriptor for the temperature file.
 * @param unsigned int temp Temperature in degrees Celsius.
 * @param unsigned int *old_temp_len In/out previous byte length written.
 *
 * @return int Returns 0 on success and -1 when a write or truncate fails (logged, non-fatal).
 * @post On success, file contains "<temp>000\n" and *old_temp_len matches written size.
 * @par Side Effects:
 *   Calls ftruncate and pwrite on the filesystem descriptor.
 * @par Threading and Reentrancy:
 *   Not thread-safe for concurrent writes to same fd/old_temp_len.
 *
 * @note Uses pwrite to avoid moving file offset.
 * @anchor spec_nv_temp_write
 */
static int
nv_temp_write(int fd, unsigned int temp, unsigned int *old_temp_len)
{
	NVSPEED_ASSERT(fd >= 0);
	NVSPEED_ASSERT(old_temp_len != NULL);
	NVSPEED_ASSERT(temp <= 999);
	char buf[8];
	unsigned int size = c_utoa_lt3_p(temp, buf) - buf;
	unsigned int written = 0;
	/* Print milidegrees, like sysfs. */
	memcpy(buf + size, "000\n", 4);
	size += 4;
	NVSPEED_ASSERT(size <= sizeof buf);
	if (unlikely(size != *old_temp_len)) {
		if (unlikely(ftruncate(fd, size) == -1)) {
			fprintf(stderr, "nvspeed: can't truncate temperature file: %s\n", strerror(errno));
			return -1;
		}
		*old_temp_len = size;
		NVSPEED_ASSERT(*old_temp_len == size);
	}
	while (written < size) {
		NVSPEED_ASSERT(written < size);
		ssize_t write_sz = pwrite(fd, buf + written, size - written, (off_t)written);
		if (unlikely(write_sz <= 0)) {
			if (write_sz == 0)
				errno = EIO;
			fprintf(stderr, "nvspeed: can't write temperature file: %s\n", strerror(errno));
			return -1;
		}
		NVSPEED_ASSERT((unsigned int)write_sz <= size - written);
		written += (unsigned int)write_sz;
	}
	NVSPEED_ASSERT(written == size);
	return 0;
}
#endif /* NVSPEED_PRINT_TEMP */

#if NVSPEED_TEMP_BFS
/**
 * @brief nv_temp_bfs_write: publish the max GPU temperature to the binaryfs counter.
 *
 * Stores temp (whole degrees Celsius) as an int64 with bfs_write. The counter
 * is created and mmap'd on first use; readers use bfs_read_weak and never
 * block.
 *
 * @pre global_bfs_temp was opened by nv_mainloop; temp is a plausible GPU temperature.
 * @param unsigned int temp Temperature in degrees Celsius.
 *
 * @return int Returns 0 on success and -1 on write failure (logged; the next loop retries).
 * @post On success, the shared counter holds temp.
 * @par Side Effects:
 *   Creates/maps the counter file if needed and stores the atomic value.
 * @par Threading and Reentrancy:
 *   Not thread-safe; single writer owned by the control loop.
 *
 * @note Compiled out when NVSPEED_TEMP_BFS is 0.
 * @note Each successful call bumps the counter seq; nv_mainloop calls it once
 *   per INTERVAL, which is the heartbeat readers use to detect a stalled writer.
 * @anchor spec_nv_temp_bfs_write
 */
static int
nv_temp_bfs_write(unsigned int temp)
{
	NVSPEED_ASSERT(temp <= 999);
	int rc = bfs_write(&global_bfs_temp, (int64_t)temp);
	if (unlikely(rc)) {
		errno = -rc;
		fprintf(stderr, "nvspeed: can't publish temperature: %s\n", strerror(errno));
		return -1;
	}
	NVSPEED_ASSERT(rc == 0);
	return 0;
}
#endif /* NVSPEED_TEMP_BFS */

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
static void
nv_mainloop(void)
{
	NVSPEED_ASSERT(nv_temptospeed != NULL);
	NVSPEED_ASSERT(NVSPEED_CURVE_LEN > 0);
	NVSPEED_ASSERT(nv_device_count == 0 || nv != NULL);
#if NVSPEED_TEMP_BFS
	int bfs_rc;
	/* Release the previous mapping so a repeated call does not leak it. */
	bfs_writer_close(&global_bfs_temp);
	bfs_rc = bfs_writer_open(&global_bfs_temp, NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	if (unlikely(bfs_rc))
		DIE_ERRNO(NVML_ERROR_UNKNOWN, -bfs_rc);
#elif NVSPEED_PRINT_TEMP
	if (global_fd_temp >= 0) {
		close(global_fd_temp);
		global_fd_temp = -1;
	}
	global_fd_temp = nv_temp_init();
	NVSPEED_ASSERT(global_fd_temp >= 0);
#endif
#if NVSPEED_PRINT_TEMP
	/* Sentinel: the first sample is always published, even 0 degrees C. */
	unsigned int last_max = (unsigned int)-1;
#endif
	unsigned int speed;
	unsigned int temp;
	for (; !nv_quit; ) {
		unsigned int max = 0;
		for (unsigned int i = 0; i < nv_device_count; ++i) {
			NVSPEED_ASSERT(i < nv_device_count);
			nv_ret = nv_nvmlDeviceGetTemperature(nv[i].device, NVML_TEMPERATURE_GPU, &temp);
			if (unlikely(nv_ret != NVML_SUCCESS))
				DIE_GRACEFUL(nv_ret);
			NVSPEED_ASSERT(nv_ret == NVML_SUCCESS);
			if (temp > max)
				max = temp;
			NVSPEED_ASSERT(max >= temp);
			DBG(fprintf(stderr, "%s:%d:%s: getting temp for GPU%d: %d.\n", __FILE__, __LINE__, ASSERT_FUNC, i, temp));
			/* Clamp out-of-range readings to the hottest curve entry. */
			unsigned int curve_index = temp < NVSPEED_CURVE_LEN ? temp : NVSPEED_CURVE_LEN - 1;
			NVSPEED_ASSERT(curve_index < NVSPEED_CURVE_LEN);
			speed = nv_temptospeed[curve_index];
			DBG(fprintf(stderr, "%s:%d:%s: getting speed for GPU%d: %d.\n", __FILE__, __LINE__, ASSERT_FUNC, i, speed));
			speed = nv_step(speed, nv[i].speed_last);
			/* Never command a speed outside the fan's hardware range. */
			if (speed < nv[i].speed_min)
				speed = nv[i].speed_min;
			else if (speed > nv[i].speed_max)
				speed = nv[i].speed_max;
			/* Avoid updating if speed has not changed. */
			if (speed == nv[i].speed_last)
				continue;
			nv[i].speed_last = speed;
			NVSPEED_ASSERT(nv[i].speed_last == speed);
			for (unsigned int j = 0; j < nv[i].num_fans; ++j) {
				NVSPEED_ASSERT(j < nv[i].num_fans);
				DBG(fprintf(stderr, "%s:%d:%s: setting speed %d to fan%d of GPU%d.\n", __FILE__, __LINE__, ASSERT_FUNC, speed, j, i));
				nv_ret = nvmlDeviceSetFanSpeed_v2(nv[i].device, j, (unsigned int)speed);
				if (unlikely(nv_ret != NVML_SUCCESS))
					DIE_GRACEFUL(nv_ret);
			}
		}
		/* The published value is a whole-degree temperature: clamp an
		 * out-of-range reading (e.g. a negative sensor value promoted to
		 * unsigned) so bogus digits never reach IPC consumers. */
		if (max > 999)
			max = 999;
		NVSPEED_ASSERT(max <= 999);
#if NVSPEED_TEMP_BFS
		/* Publish every loop: the bumped seq is the writer heartbeat. */
		nv_temp_bfs_write(max);
#elif NVSPEED_PRINT_TEMP
		/* Write to tmpfs, if temp has changed; retry after a failed write. */
		if (max != last_max && nv_temp_write(global_fd_temp, max, &global_temp_old_sz) == 0)
			last_max = max;
#endif
		/* Keep sleeping for the remaining time after a signal, and repair
		 * an invalid interval instead of busy-looping on repeated EINVAL. */
		struct timespec req = nv_ts;
		struct timespec rem;
		while (!nv_quit && nanosleep(&req, &rem) == -1) {
			if (errno == EINTR) {
				req = rem;
				continue;
			}
			fprintf(stderr, "nvspeed: nanosleep: %s; falling back to 1s.\n", strerror(errno));
			nv_ts.tv_sec = 1;
			nv_ts.tv_nsec = 0;
			req = nv_ts;
		}
	}
}

/**
 * @brief nv_puts_len: write a fixed-length buffer to a named file.
 *
 * Opens filename with O_WRONLY|oflag and mode 0600, writes all len bytes from
 * buf (retrying short writes), and closes fd.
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
static int
nv_puts_len(const char *filename, int oflag, const char *buf, unsigned int len)
{
	NVSPEED_ASSERT(filename != NULL);
	NVSPEED_ASSERT(buf != NULL || len == 0);
	int fd = open(filename, O_WRONLY | oflag, S_IRUSR | S_IWUSR);
	NVSPEED_ASSERT(fd >= -1);
	unsigned int written = 0;
	if (unlikely(fd == -1))
		return -1;
	NVSPEED_ASSERT(fd >= 0);
	while (written < len) {
		NVSPEED_ASSERT(written < len);
		ssize_t write_sz = write(fd, buf + written, len - written);
		if (write_sz == -1 && errno == EINTR)
			continue;
		if (unlikely(write_sz <= 0)) {
			close(fd);
			return -1;
		}
		NVSPEED_ASSERT((size_t)write_sz <= len - written);
		written += (unsigned int)write_sz;
	}
	NVSPEED_ASSERT(written == len);
	if (unlikely(close(fd) == -1))
		return -1;
	return 0;
}

/**
 * @brief nv_mode_setup: create runtime directory, lock file, and curve metadata.
 *
 * Ensures NVSPEED_PATH exists as a private directory, takes an advisory lock
 * on the lock file, writes the active curve name when medium/high is selected,
 * and permissions the curve file through a no-follow descriptor when it
 * exists.
 *
 * @pre nv_temptospeed points to default/medium/high curve table.
 *
 * @return void No value is returned on success.
 * @post On success, the runtime directory and locked lock file exist, with curve
 *   metadata for the medium/high tables; on failure, process exits.
 * @par Side Effects:
 *   Creates directory/files, writes files, changes permissions, prints errors, may exit.
 * @par Threading and Reentrancy:
 *   Not thread-safe; intended for single-instance startup.
 *
 * @note The advisory lock is released by the kernel when the process exits, so a
 *   killed daemon cannot leave a stale lock behind.
 * @anchor spec_nv_mode_setup
 */
static void
nv_mode_setup(void)
{
	NVSPEED_ASSERT(nv_temptospeed != NULL);
	if (mkdir(NVSPEED_PATH, S_IRWXU) != 0 && errno != EEXIST) {
		fprintf(stderr, "nvspeed: can't mkdir %s: ", NVSPEED_PATH);
		perror("");
		exit(EXIT_FAILURE);
	}
	{
		struct stat st;
		if (lstat(NVSPEED_PATH, &st) == -1 || !S_ISDIR(st.st_mode) ||
		    st.st_uid != geteuid() || (st.st_mode & (S_IWGRP | S_IWOTH)) != 0) {
			fprintf(stderr, "nvspeed: insecure runtime directory %s: must be a directory "
			        "owned by this user and not group/other writable.\n", NVSPEED_PATH);
			exit(EXIT_FAILURE);
		}
	}
	const int lock_existed = access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0;
	nv_fd_lock = open(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, O_CREAT | O_RDWR | O_CLOEXEC, S_IRUSR | S_IWUSR);
	if (unlikely(nv_fd_lock == -1)) {
		fprintf(stderr, "nvspeed: can't open %s: ", NVSPEED_PATH "/" NVSPEED_FILE_LOCK);
		perror("");
		exit(EXIT_FAILURE);
	}
	if (unlikely(flock(nv_fd_lock, LOCK_EX | LOCK_NB) != 0)) {
		close(nv_fd_lock);
		nv_fd_lock = -1;
		fprintf(stderr, "nvspeed: another instance is already running.\n");
		exit(EXIT_FAILURE);
	}
	if (lock_existed)
		(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	if (nv_temptospeed == nv_table_temptospeed_med) {
		if (unlikely(nv_puts_len(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_CREAT | O_EXCL, S_LITERAL("medium\n")) == -1)) {
			int err = errno;
			fprintf(stderr, "nvspeed: can't write to %s.\n", NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
			nv_exit(nv_ret, err);
		}
	} else if (nv_temptospeed == nv_table_temptospeed_high) {
		if (unlikely(nv_puts_len(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_CREAT | O_EXCL, S_LITERAL("high\n")) == -1)) {
			int err = errno;
			fprintf(stderr, "nvspeed: can't write to %s.\n", NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
			nv_exit(nv_ret, err);
		}
	}
	{
		/* Never follow a symlink planted at the curve path. */
		int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
		if (unlikely(fd == -1)) {
			if (errno != ENOENT) {
				int err = errno;
				fprintf(stderr, "nvspeed: can't chmod %s.\n", NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
				nv_exit(nv_ret, err);
			}
		} else {
			if (unlikely(fchmod(fd, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH) == -1)) {
				int err = errno;
				(void)close(fd);
				fprintf(stderr, "nvspeed: can't chmod %s.\n", NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
				nv_exit(nv_ret, err);
			}
			(void)close(fd);
		}
	}
}

/**
 * @brief Text printed to stderr for invalid or help CLI arguments.
 *
 * @pre None; initialized at translation-unit load.
 * @return void A variable has no return value.
 * @post Remains constant for the process lifetime.
 * @par Side Effects:
 *   Read by main; writing it to a stream has no extra side effects.
 * @par Threading and Reentrancy:
 *   Immutable after initialization; safe to read concurrently.
 *
 * @note Printed verbatim, including the trailing newline of the last line.
 * @anchor spec_global_usage
 */
static const char *usage = "Usage: nvspeed [OPTIONS]...\n"
                           "Options:\n"
                           "  --medium\n"
                           "    Medium fan speed.\n"
                           "  --high\n"
                           "    High fan speed.\n";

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
int
main(int argc, char **argv)
{
	NVSPEED_ASSERT(argc >= 0);
	NVSPEED_ASSERT(argv != NULL);
	if (argc > 2) {
		fprintf(stderr, "%s", usage);
		exit(EXIT_FAILURE);
	}
	NVSPEED_ASSERT(argc <= 2);
	if (argc == 2) {
		if (!strcmp(argv[1], "--medium")) {
			printf("nvspeed: using medium fan speed.\n");
			nv_temptospeed = nv_table_temptospeed_med;
		} else if (!strcmp(argv[1], "--high")) {
			printf("nvspeed: using high fan speed.\n");
			nv_temptospeed = nv_table_temptospeed_high;
		} else {
			fprintf(stderr, "%s", usage);
			exit(EXIT_FAILURE);
		}
	}
	NVSPEED_ASSERT(nv_temptospeed != NULL);
	nv_mode_setup();
	/* nv_init returns 0 or exits through DIE_GRACEFUL. */
	(void)nv_init();
	nv_mainloop();
	nv_cleanup();
	return EXIT_SUCCESS;
}
