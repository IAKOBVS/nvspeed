#ifndef NVSPEED_FIXTURE_H
#define NVSPEED_FIXTURE_H 1

#include "test.h"
#include "fake_nvml.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../../config.h"

/* Tests that cover the kept legacy text backend request it explicitly. */
#ifdef NVSPEED_TEST_TEXT_IPC
#	undef NVSPEED_TEMP_BFS
#	define NVSPEED_TEMP_BFS 0
#	undef NVSPEED_PRINT_TEMP
#	define NVSPEED_PRINT_TEMP 1
#endif

/* Tests that cover the STEPDOWN_MAX == 0 "no ramp-down limit" path. */
#ifdef NVSPEED_TEST_STEPDOWN_ZERO
#	undef STEPDOWN_MAX
#	define STEPDOWN_MAX 0
#endif

#undef NVML_HEADER
#define NVML_HEADER "test/include/fake_nvml.h"
#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-it"
#ifdef NVSPEED_TEST_LONG_PATH
/* Exceed BFS_PATH_MAX so bfs_writer_open() reports -ENAMETOOLONG. */
#	define NVSPEED_TEST_LONG_SEG "0123456789abcdef0123456789abcdef"
#	define NVSPEED_TEST_LONG_COMP \
		NVSPEED_TEST_LONG_SEG NVSPEED_TEST_LONG_SEG NVSPEED_TEST_LONG_SEG \
		NVSPEED_TEST_LONG_SEG NVSPEED_TEST_LONG_SEG NVSPEED_TEST_LONG_SEG \
		NVSPEED_TEST_LONG_SEG NVSPEED_TEST_LONG_SEG
#	undef NVSPEED_PATH
#	define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/" NVSPEED_TEST_LONG_COMP
#endif

#define NVSPEED_FIXTURE_PASTE_(a, b) a##b
#define NVSPEED_FIXTURE_PASTE(a, b) NVSPEED_FIXTURE_PASTE_(a, b)

#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wunused-function"
#	pragma GCC diagnostic ignored "-Wunused-variable"
#endif
static int (*const sys_chmod_fn)(const char *, mode_t) = chmod;
static int (*const sys_fchmod_fn)(int, mode_t) = fchmod;
static int (*const sys_ftruncate_fn)(int, off_t) = ftruncate;
static ssize_t (*const sys_write_fn)(int, const void *, size_t) = write;
static ssize_t (*const sys_pwrite_fn)(int, const void *, size_t, off_t) = pwrite;
static int (*const sys_close_fn)(int) = close;
static int (*const sys_chmod_real_fn)(const char *, mode_t) = chmod;
static void (*(*const sys_signal_fn)(int, void (*)(int)))(int) = signal;
static int (*const sys_sigaction_fn)(int, const struct sigaction *, struct sigaction *) = sigaction;
static void *(*const sys_calloc_fn)(size_t, size_t) = calloc;
static int (*const sys_nanosleep_fn)(const struct timespec *, struct timespec *) = nanosleep;

static int test_chmod_fail;
static int test_fchmod_fail;
static int test_chmod_skip;
static int test_ftruncate_fail;
static int test_write_fail;
static int test_write_zero;
static int test_write_eintr;
static int test_pwrite_fail;
static int test_pwrite_zero;
static int test_close_fail;
static unsigned int test_write_max;
static unsigned int test_pwrite_max;
static unsigned int test_chmod_calls;
static unsigned int test_ftruncate_calls;
static unsigned int test_write_calls;
static unsigned int test_pwrite_calls;
static unsigned int test_close_calls;
static int test_signal_fail_at;
static unsigned int test_signal_calls;
static int test_calloc_fail;
static int test_nanosleep_fail;
static int test_nanosleep_immediate;
static unsigned int test_nanosleep_calls;
static struct timespec test_nanosleep_last;
static char test_chmod_last[256];
static char test_last_written[64];
static size_t test_last_written_len;

static void
(*test_signal(int signum, void (*handler)(int)))(int)
{
	++test_signal_calls;
	if (test_signal_fail_at && test_signal_calls == (unsigned int)test_signal_fail_at)
		return SIG_ERR;
	return sys_signal_fn(signum, handler);
}

static int
test_sigaction(int signum, const struct sigaction *act, struct sigaction *oldact)
{
	++test_signal_calls;
	if (test_signal_fail_at && test_signal_calls == (unsigned int)test_signal_fail_at) {
		errno = EINVAL;
		return -1;
	}
	return sys_sigaction_fn(signum, act, oldact);
}

static void *
test_calloc(size_t count, size_t size)
{
	if (test_calloc_fail)
		return NULL;
	return sys_calloc_fn(count, size);
}

static int
test_nanosleep(const struct timespec *req, struct timespec *rem)
{
	++test_nanosleep_calls;
	test_nanosleep_last = *req;
	if (test_nanosleep_fail || req->tv_sec < 0 || req->tv_nsec < 0 ||
	    req->tv_nsec >= 1000000000L) {
		errno = EINVAL;
		return -1;
	}
	if (test_nanosleep_immediate)
		return 0;
	return sys_nanosleep_fn(req, rem);
}

static int
test_fchmod(int fd, mode_t mode)
{
	if (test_fchmod_fail) {
		errno = EACCES;
		return -1;
	}
	return sys_fchmod_fn(fd, mode);
}

static int
test_chmod(const char *path, mode_t mode)
{
	++test_chmod_calls;
	snprintf(test_chmod_last, sizeof test_chmod_last, "%s", path);
	if (test_chmod_fail) {
		errno = EACCES;
		return -1;
	}
	if (test_chmod_skip)
		return 0;
	return sys_chmod_fn(path, mode);
}

static int
test_ftruncate(int fd, off_t len)
{
	++test_ftruncate_calls;
	if (test_ftruncate_fail) {
		errno = EIO;
		return -1;
	}
	return sys_ftruncate_fn(fd, len);
}

static ssize_t
test_write(int fd, const void *buf, size_t len)
{
	++test_write_calls;
	if (test_write_eintr) {
		test_write_eintr = 0;
		errno = EINTR;
		return -1;
	}
	if (test_write_zero)
		return 0;
	if (test_write_max && len > test_write_max)
		len = test_write_max;
	test_last_written_len = len < sizeof test_last_written ? len : sizeof test_last_written;
	memcpy(test_last_written, buf, test_last_written_len);
	if (test_write_fail && len > 0) {
		errno = EIO;
		return -1;
	}
	return sys_write_fn(fd, buf, len);
}

static ssize_t
test_pwrite(int fd, const void *buf, size_t len, off_t off)
{
	++test_pwrite_calls;
	if (test_pwrite_zero)
		return 0;
	if (test_pwrite_fail) {
		errno = EIO;
		return -1;
	}
	if (test_pwrite_max && len > test_pwrite_max)
		len = test_pwrite_max;
	return sys_pwrite_fn(fd, buf, len, off);
}

static int
test_close(int fd)
{
	int ret;
	++test_close_calls;
	ret = sys_close_fn(fd);
	if (test_close_fail) {
		errno = EIO;
		return -1;
	}
	return ret;
}


#define chmod test_chmod
#define fchmod test_fchmod
#define ftruncate test_ftruncate
#define write test_write
#define pwrite test_pwrite
#define close test_close
#define signal test_signal
#define sigaction(signum, act, oldact) test_sigaction((signum), (act), (oldact))
#define calloc test_calloc
#define nanosleep test_nanosleep
#if NVSPEED_TEST_GCOV
/* Forked children leave through _Exit/_exit, which skip atexit: flush gcov
 * counters explicitly so coverage of child-only error paths is recorded. */
void __gcov_dump(void);
static void
test_gcov__Exit(int code)
{
	__gcov_dump();
	_Exit(code);
}
static void
test_gcov__exit(int code)
{
	__gcov_dump();
	_exit(code);
}
#	define _Exit test_gcov__Exit
#	define _exit test_gcov__exit
#	include "coverage_inline.h"
#endif
#define NVSPEED_TEST_PRODUCTION_MAIN NVSPEED_FIXTURE_PASTE(spec_main_nvspeed_, NVSPEED_TEST_MAIN)
#define main NVSPEED_TEST_PRODUCTION_MAIN
#include "../../nvspeed.c"
#undef main
#undef calloc
#undef nanosleep
#undef signal
#undef close
#undef pwrite
#undef write
#undef ftruncate
#undef chmod
#undef fchmod
#define TEST_ERR NVSPEED_TEST_TMPDIR "/nvspeed-stderr.log"
#define TEST_EVIDENCE NVSPEED_TEST_TMPDIR "/nvspeed-evidence"
#define TEST_CLI_STDOUT NVSPEED_TEST_TMPDIR "/nvspeed-cli-stdout"
#define TEST_READY NVSPEED_TEST_TMPDIR "/nvspeed-ready"

static struct sigaction saved_term;
static struct sigaction saved_int;
static struct sigaction saved_hup;
static unsigned int test_temp_reads;
static unsigned int test_stop_at;

static const unsigned char test_low_curve[120] = {0};

static void
test_cleanup_paths(void)
{
	(void)sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0755);
	unlink(TEST_ERR);
	unlink(TEST_EVIDENCE);
	unlink(TEST_CLI_STDOUT);
	unlink(TEST_READY);
	unlink(NVSPEED_PATH "/stderr.log");
	unlink(NVSPEED_PATH "/evidence");
	unlink(NVSPEED_PATH "/cli-stdout");
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_LOCK);
	rmdir(NVSPEED_PATH);
}

static void
test_stop_after_reads(void)
{
	if (++test_temp_reads >= test_stop_at)
		nv_quit = 1;
}

static void
test_close_temp_writers(void)
{
#if NVSPEED_PRINT_TEMP
	if (global_fd_temp >= 0) {
		close(global_fd_temp);
		global_fd_temp = -1;
	}
#endif
#if NVSPEED_TEMP_BFS
	bfs_writer_close(&global_bfs_temp);
#endif
}

#if NVSPEED_TEMP_BFS
static int
test_bfs_read_seq(int64_t *out, uint64_t *seq)
{
	bfs_reader_ty reader = {0};
	if (bfs_reader_open(&reader, NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS))
		return -1;
	int rc = bfs_read_weak_seq(&reader, out, seq) ? 0 : -1;
	bfs_reader_close(&reader);
	return rc;
}

static int
test_bfs_read(int64_t *out)
{
	uint64_t seq;
	return test_bfs_read_seq(out, &seq);
}
#endif

static void
test_reset_all(void)
{
	test_close_temp_writers();
	nv_mode_cleanup();
	test_cleanup_paths();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	nvml_fake_reset();
	test_chmod_fail = 0;
	test_fchmod_fail = 0;
	test_chmod_skip = 0;
	test_ftruncate_fail = 0;
	test_write_fail = 0;
	test_write_zero = 0;
	test_pwrite_fail = 0;
	test_pwrite_zero = 0;
	test_close_fail = 0;
	test_signal_fail_at = 0;
	test_signal_calls = 0;
	test_calloc_fail = 0;
	test_nanosleep_fail = 0;
	test_nanosleep_immediate = 0;
	test_nanosleep_calls = 0;
	test_nanosleep_last.tv_sec = 0;
	test_nanosleep_last.tv_nsec = 0;
	test_write_max = 0;
	test_write_eintr = 0;
	test_pwrite_max = 0;
	test_chmod_calls = 0;
	test_ftruncate_calls = 0;
	test_write_calls = 0;
	test_pwrite_calls = 0;
	test_close_calls = 0;
	test_chmod_last[0] = '\0';
	test_temp_reads = 0;
	test_stop_at = 1;
	errno = 0;
	nv_quit = 0;
	nv_inited = 0;
	nv_ret = NVML_SUCCESS;
	nv_device_count = 0;
	nv_temptospeed = FAN_CURVE_DEFAULT;
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 0;
#if NVSPEED_PRINT_TEMP
	global_temp_old_sz = 0;
#endif
	free(nv);
	nv = NULL;
}

static int
test_open_fd_count(void)
{
	DIR *dir = opendir("/proc/self/fd");
	struct dirent *entry;
	int count = 0;
	if (dir == NULL)
		return -1;
	while ((entry = readdir(dir)) != NULL) {
		if (entry->d_name[0] != '.')
			++count;
	}
	closedir(dir);
	return count;
}

static char *
test_read_file(const char *path, size_t *out_len)
{
	char *buf = malloc(8192);
	size_t len = 0;
	ssize_t n;
	int fd = open(path, O_RDONLY);
	if (buf == NULL || fd < 0) {
		free(buf);
		return NULL;
	}
	while ((n = read(fd, buf + len, 8191 - len)) > 0) {
		len += (size_t)n;
		if (len >= 8191)
			break;
	}
	close(fd);
	buf[len] = '\0';
	if (out_len)
		*out_len = len;
	return buf;
}

static int
test_write_file(const char *path, const char *text)
{
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	ssize_t n;
	if (fd < 0)
		return -1;
	n = write(fd, text, strlen(text));
	close(fd);
	return n == (ssize_t)strlen(text) ? 0 : -1;
}

static int
test_child_stderr(const char *path)
{
	fflush(stdout);
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	if (fd < 0)
		return -1;
	if (dup2(fd, STDERR_FILENO) < 0) {
		close(fd);
		return -1;
	}
	close(fd);
	return 0;
}

static int
test_expect_child(const char *label, pid_t pid, int expected_status, const char *needle)
{
	int status = 0;
	char *err;
	int ok = 1;
	if (waitpid(pid, &status, 0) != pid) {
		fprintf(stderr, "FAIL: %s: waitpid\n", label);
		return 1;
	}
	if (!WIFEXITED(status) || WEXITSTATUS(status) != expected_status) {
		fprintf(stderr, "FAIL: %s: status=%d exited=%d code=%d\n", label, status,
		        WIFEXITED(status), WIFEXITED(status) ? WEXITSTATUS(status) : -1);
		return 1;
	}
	err = test_read_file(TEST_ERR, NULL);
	if (err == NULL) {
		fprintf(stderr, "FAIL: %s: no stderr capture\n", label);
		return 1;
	}
	if (needle && strstr(err, needle) == NULL) {
		fprintf(stderr, "FAIL: %s: stderr %s\n", label, err);
		ok = 0;
	}
	free(err);
	return ok ? 0 : 1;
}

/* assert() aborts, which normally skips gcov's atexit dump. Dumping from the
 * handler (and then letting abort re-raise) preserves coverage of the failing
 * assert branch. */
static void
test_abort_dump(int signum)
{
	(void)signum;
#if NVSPEED_TEST_GCOV
	__gcov_dump();
#endif
}

static int
test_expect_child_abort(const char *label, pid_t pid)
{
	int status = 0;
	char *err;
	int ok = 1;
	if (waitpid(pid, &status, 0) != pid) {
		fprintf(stderr, "FAIL: %s: waitpid\n", label);
		return 1;
	}
	if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
		fprintf(stderr, "FAIL: %s: status=%d signaled=%d sig=%d\n", label, status,
		        WIFSIGNALED(status), WIFSIGNALED(status) ? WTERMSIG(status) : -1);
		return 1;
	}
	err = test_read_file(TEST_ERR, NULL);
	if (err == NULL) {
		fprintf(stderr, "FAIL: %s: no stderr capture\n", label);
		return 1;
	}
	if (strstr(err, "Assertion") == NULL) {
		fprintf(stderr, "FAIL: %s: stderr %s\n", label, err);
		ok = 0;
	}
	free(err);
	return ok ? 0 : 1;
}

static void
test_setup_devices(unsigned int count, const unsigned int *last, const unsigned int *fans)
{
	nv = calloc(count, sizeof(*nv));
	assert(nv != NULL);
	nv_device_count = count;
	nv_inited = 0;
	for (unsigned int i = 0; i < count; ++i) {
		nv[i].device = nvml_fake_handle(i);
		nv[i].speed_last = last[i];
		nv[i].num_fans = fans[i];
		nv[i].speed_min = nvml_fake.min_speed;
		nv[i].speed_max = nvml_fake.max_speed;
	}
}

static void
test_free_devices(void)
{
	test_close_temp_writers();
	free(nv);
	nv = NULL;
	nv_device_count = 0;
}

static void
test_run_loop(unsigned int expected_reads)
{
	/* nv_mainloop opens the temp backend; release the previous run's handle. */
	test_close_temp_writers();
	nv_quit = 0;
	test_temp_reads = 0;
	test_stop_at = expected_reads;
	nvml_fake.temp_hook = test_stop_after_reads;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;
}


static int
test_init_failure_case(int which)
{
	pid_t pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		switch (which) {
		case 0: nvml_fake.fail_init = 1; break;
		case 1: nvml_fake.fail_count = 1; break;
		case 2: nvml_fake.fail_handle = 1; break;
		case 3: nvml_fake.fail_minmax = 1; break;
		case 4: nvml_fake.fail_fanspeed = 1; break;
		case 5: nvml_fake.fail_numfans = 1; break;
		case 6:
			nvml_fake.min_speed = 0;
			nv_temptospeed = test_low_curve;
			break;
		case 7:
			nvml_fake.device_count = 2;
			nvml_fake.num_fans[0] = 1;
			nvml_fake.num_fans[1] = 1;
			nvml_fake.fail_handle_after = 1;
			break;
		default: _exit(78);
		}
		(void)nv_init();
		_exit(0);
	}
	return test_expect_child("nv_init failure", pid, EXIT_FAILURE, "nvspeed:");
}


static int
test_loop_fatal_case(int which)
{
	pid_t pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int last = 33;
		unsigned int fans = 1;
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nvml_fake.temp[0] = 60;
		nv = calloc(1, sizeof(*nv));
		if (!nv)
			_exit(78);
		nv[0].device = nvml_fake_handle(0);
		nv[0].speed_last = last;
		nv[0].num_fans = fans;
		nv_device_count = 1;
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		if (which == 0) {
			nvml_fake.fail_temp = 1;
			nvml_fake.fail_temp_v = 1;
		} else {
			nvml_fake.fail_set_speed = 1;
		}
		nv_quit = 0;
		nv_mainloop();
		_exit(0);
	}
	return test_expect_child("nv_mainloop fatal", pid, EXIT_FAILURE, "nvspeed:");
}


static int
test_mode_setup_failure_case(int which)
{
	pid_t pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_temptospeed = nv_table_temptospeed_med;
		nv_ret = NVML_ERROR_UNKNOWN;
		if (which == 0) {
			static int held_fd;
			held_fd = open(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, O_CREAT | O_RDWR, 0600);
			if (held_fd < 0 || flock(held_fd, LOCK_EX | LOCK_NB) != 0)
				_exit(79);
		} else if (which == 1) {
			nv_mode_cleanup();
			if (sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0555) != 0)
				_exit(79);
		} else if (which == 2) {
			test_write_fail = 1;
		} else if (which == 4) {
			nv_ret = NVML_SUCCESS;
			test_fchmod_fail = 1;
		} else {
			test_fchmod_fail = 1;
		}
		nv_mode_setup();
		_exit(0);
	}
	char label[64];
	snprintf(label, sizeof label, "nv_mode_setup failure %d", which);
	return test_expect_child(label, pid, EXIT_FAILURE,
	                         which == 0 ? "another instance" :
	                         which == 1 ? "can't mkdir" :
	                         which == 2 ? "can't write to" : "can't chmod");
}


static void
test_signal_child(int signum)
{
	int ready_fd;
	(void)signum;
	test_reset_all();
	nvml_fake_reset();
	if (test_child_stderr(TEST_ERR) != 0)
		_exit(77);
	nv_sig_setup();
	nv_mode_setup();
	/* The parent must not signal before the handlers above are installed:
	 * a signal delivered in between is lost (SIGINT is inherited ignored),
	 * leaving the child spinning forever. */
	ready_fd = open(TEST_READY, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	if (ready_fd < 0)
		_exit(81);
	close(ready_fd);
	nvml_fake.device_count = 1;
	nvml_fake.num_fans[0] = 1;
	nv = calloc(1, sizeof(*nv));
	if (!nv)
		_exit(78);
	nv[0].device = nvml_fake_handle(0);
	nv[0].num_fans = 1;
	nv[0].speed_last = 33;
	nv_device_count = 1;
	nv_inited = 1;
	while (!nv_quit) {
		struct timespec short_sleep = {0, 10000000};
		nanosleep(&short_sleep, NULL);
	}
	nv_cleanup();
	{
		int fd = open(TEST_EVIDENCE, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		char evidence[64];
		int n;
		if (fd < 0)
			_exit(79);
		n = snprintf(evidence, sizeof evidence, "%u %u %u", nvml_fake.set_policy_calls,
		             nvml_fake.shutdown_calls, access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0);
		if (write(fd, evidence, (size_t)n) != (ssize_t)n)
			_exit(80);
		close(fd);
	}
	nv = NULL;
	_exit(0);
}


#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic pop
#endif

#endif
