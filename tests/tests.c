#include "tests/test.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "config.h"

#undef NVML_HEADER
#define NVML_HEADER "tests/fake_nvml.h"
#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-it"

static int (*const sys_chmod_fn)(const char *, mode_t) = chmod;
static int (*const sys_ftruncate_fn)(int, off_t) = ftruncate;
static ssize_t (*const sys_write_fn)(int, const void *, size_t) = write;
static ssize_t (*const sys_pwrite_fn)(int, const void *, size_t, off_t) = pwrite;
static int (*const sys_close_fn)(int) = close;
static int (*const sys_chmod_real_fn)(const char *, mode_t) = chmod;

static int test_chmod_fail;
static int test_ftruncate_fail;
static int test_write_fail;
static int test_pwrite_fail;
static int test_close_fail;
static unsigned int test_chmod_calls;
static unsigned int test_write_calls;
static unsigned int test_pwrite_calls;
static unsigned int test_close_calls;
static char test_chmod_last[256];
static char test_last_written[64];
static size_t test_last_written_len;

static int
test_chmod(const char *path, mode_t mode)
{
	++test_chmod_calls;
	snprintf(test_chmod_last, sizeof test_chmod_last, "%s", path);
	if (test_chmod_fail) {
		errno = EACCES;
		return -1;
	}
	return sys_chmod_fn(path, mode);
}

static int
test_ftruncate(int fd, off_t len)
{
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
	if (test_pwrite_fail) {
		errno = EIO;
		return -1;
	}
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
#define ftruncate test_ftruncate
#define write test_write
#define pwrite test_pwrite
#define close test_close
#define main spec_main_nvspeed_unused
#define NVSPEED_TEST_IN_TU 1
#include "nvspeed.c"
#undef main
#undef NVSPEED_TEST_IN_TU
#undef close
#undef pwrite
#undef write
#undef ftruncate
#undef chmod

#define TEST_ERR NVSPEED_TEST_TMPDIR "/nvspeed-stderr.log"
#define TEST_EVIDENCE NVSPEED_TEST_TMPDIR "/nvspeed-evidence"
#define TEST_CLI_STDOUT NVSPEED_TEST_TMPDIR "/nvspeed-cli-stdout"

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
	unlink(NVSPEED_PATH "/stderr.log");
	unlink(NVSPEED_PATH "/evidence");
	unlink(NVSPEED_PATH "/cli-stdout");
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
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
test_reset_all(void)
{
	nv_mode_cleanup();
	test_cleanup_paths();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	nvml_fake_reset();
	test_chmod_fail = 0;
	test_ftruncate_fail = 0;
	test_write_fail = 0;
	test_pwrite_fail = 0;
	test_close_fail = 0;
	test_chmod_calls = 0;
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
	global_temp_old_sz = 0;
	free(nv);
	nv = NULL;
}

static void
test_close_temp_fd(void)
{
	if (global_fd_temp >= 0) {
		close(global_fd_temp);
		global_fd_temp = -1;
	}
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
	}
}

static void
test_free_devices(void)
{
	test_close_temp_fd();
	free(nv);
	nv = NULL;
	nv_device_count = 0;
}

static void
test_run_loop(unsigned int expected_reads)
{
	nv_quit = 0;
	test_temp_reads = 0;
	test_stop_at = expected_reads;
	nvml_fake.temp_hook = test_stop_after_reads;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;
}

static int
test_spec_c_utoa_lt3_p_boundaries(void)
{
	char buf[8];
	char *end;
	memset(buf, 'x', sizeof buf);
	end = c_utoa_lt3_p(10, buf);
	T_ASSERT_EQ(end - buf, 2);
	T_ASSERT_MEM(buf, "10", 2);
	T_ASSERT_EQ(buf[2], 'x');
	end = c_utoa_lt3_p(999, buf);
	T_ASSERT_EQ(end - buf, 3);
	T_ASSERT_MEM(buf, "999", 3);
	T_ASSERT_EQ(buf[3], 'x');
	end = c_utoa_lt3_p(0, buf);
	T_ASSERT_EQ(end - buf, 1);
	T_ASSERT_EQ(buf[0], '0');
	return 0;
}

static int
test_spec_nv_step_all_paths(void)
{
	T_ASSERT_EQ(nv_step(80, 33), 80);
	T_ASSERT_EQ(nv_step(33, 33), 33);
	T_ASSERT_EQ(nv_step(33, 80), 76);
	T_ASSERT_EQ(nv_step(33, 37), 33);
	T_ASSERT_EQ(nv_step(33, 36), 33);
	T_ASSERT_EQ(nv_step(33, 4), 33);
	T_ASSERT_EQ(nv_step(33, 0), 33);
	T_ASSERT_EQ(nv_step(10, 40), 36);
	return 0;
}

static int
test_spec_macros_value_preserving(void)
{
	unsigned char table[4];
	T_ASSERT_EQ(LEN(table), 4);
	T_ASSERT_EQ(S_LEN("abc"), 3);
	T_ASSERT_EQ((int)likely(1), 1);
	T_ASSERT_EQ((int)unlikely(0), 0);
	T_ASSERT(HAVE_NANOSLEEP == 0 || HAVE_NANOSLEEP == 1);
	T_ASSERT(strlen(ASSERT_FUNC) > 0);
	{
		char buf[8];
		DBG(buf[0] = 'd');
#ifdef DEBUG
		T_ASSERT_EQ(buf[0], 'd');
#else
		(void)buf;
#endif
	}
	return 0;
}

static int
test_spec_nv_nvmlDeviceGetTemperature_success(void)
{
	unsigned int temp = 0;
	nvmlReturn_t ret;
	test_reset_all();
	nvml_fake.temp[0] = 61;
	ret = nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, &temp);
	T_ASSERT_EQ(ret, NVML_SUCCESS);
	T_ASSERT_EQ(temp, 61);
	T_ASSERT_EQ(nvml_fake.last_sensor, (unsigned int)NVML_TEMPERATURE_GPU);
#if USE_NVML_DEVICEGETTEMPERATUREV
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 1);
	T_ASSERT_EQ(nvml_fake.last_version, (unsigned int)nvmlTemperature_v1);
#else
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 1);
#endif
	return 0;
}

static int
test_spec_nv_nvmlDeviceGetTemperature_failure(void)
{
	unsigned int temp = 0;
	nvmlReturn_t ret;
	test_reset_all();
	nvml_fake.temp[0] = 62;
	nvml_fake.fail_temp = 1;
	nvml_fake.fail_temp_v = 1;
	ret = nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, &temp);
	T_ASSERT_EQ(ret, NVML_ERROR_UNKNOWN);
	T_ASSERT_EQ(temp, 62);
	return 0;
}

static int
test_spec_nv_init_success(void)
{
	unsigned int fans[2] = {1, 2};
	unsigned int speeds[2] = {33, 50};
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.num_fans[0] = fans[0];
	nvml_fake.num_fans[1] = fans[1];
	nvml_fake.fan_last[0] = speeds[0];
	nvml_fake.fan_last[1] = speeds[1];
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_inited, 1);
	T_ASSERT_EQ(nv_device_count, 2);
	T_ASSERT(nv != NULL);
	T_ASSERT(nv[0].device == nvml_fake_handle(0));
	T_ASSERT(nv[1].device == nvml_fake_handle(1));
	T_ASSERT_EQ(nv[0].num_fans, fans[0]);
	T_ASSERT_EQ(nv[1].num_fans, fans[1]);
	T_ASSERT_EQ(nv[0].speed_last, speeds[0]);
	T_ASSERT_EQ(nv[1].speed_last, speeds[1]);
	T_ASSERT_EQ(nvml_fake.init_calls, 1);
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 0);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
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
		case 6: nv_temptospeed = test_low_curve; break;
		default: _exit(78);
		}
		(void)nv_init();
		_exit(0);
	}
	return test_expect_child("nv_init failure", pid,
	                         which == 6 ? EXIT_SUCCESS : EXIT_FAILURE, "nvspeed:");
}

static int
test_spec_nv_init_failure_paths(void)
{
	for (int which = 0; which < 7; ++which) {
		test_reset_all();
		if (test_init_failure_case(which) != 0)
			return 1;
	}
	return 0;
}

static int
test_spec_nv_exit_status_and_diagnostics(void)
{
	for (int success = 0; success < 2; ++success) {
		pid_t pid;
		test_reset_all();
		test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "stale\n");
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			if (test_child_stderr(TEST_ERR) != 0)
				_exit(77);
			errno = 0;
			nv_exit(success ? NVML_SUCCESS : NVML_ERROR_UNKNOWN);
			_exit(0);
		}
		if (test_expect_child("nv_exit", pid, success ? EXIT_SUCCESS : EXIT_FAILURE,
		                      success ? "Success" : "fake nvml error") != 0)
			return 1;
		T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	}
	return 0;
}

static int
test_spec_nv_mainloop_immediate_increase(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	nvml_fake.temp[0] = 60;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].fan, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_table_temptospeed_med[60]);
	T_ASSERT_EQ(nv[0].speed_last, nv_table_temptospeed_med[60]);
	test_free_devices();
	return 0;
}

static int
test_spec_nv_mainloop_unchanged_speed_skip(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	nvml_fake.temp[0] = 0;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	T_ASSERT_EQ(nv[0].speed_last, 33);
	test_free_devices();
	return 0;
}

static int
test_spec_nv_mainloop_rampdown(void)
{
	unsigned int last;
	unsigned int fans = 1;
	unsigned int cases[5] = {80, 37, 36, 4, 0};
	unsigned int expected[5] = {76, 33, 33, 33, 33};
	for (unsigned int c = 0; c < 5; ++c) {
		test_reset_all();
		last = cases[c];
		nvml_fake.temp[0] = 0;
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
		T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
		T_ASSERT_EQ(nvml_fake.speed_calls[0].value, expected[c]);
		T_ASSERT_EQ(nv[0].speed_last, expected[c]);
		test_free_devices();
	}
	return 0;
}

static int
test_spec_nv_mainloop_curve_indexing(void)
{
	unsigned int temps[6] = {0, 52, 59, 82, 46, 69};
	unsigned int expected[6] = {33, 35, 50, 100, 36, 99};
	unsigned int last = 0;
	unsigned int fans = 1;
	for (unsigned int c = 0; c < 6; ++c) {
		test_reset_all();
		if (c >= 4)
			nv_temptospeed = nv_table_temptospeed_high;
		nvml_fake.temp[0] = temps[c];
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
		T_ASSERT_EQ(nvml_fake.speed_calls[0].value, expected[c]);
		test_free_devices();
	}
	return 0;
}

static int
test_spec_nv_mainloop_multi_fan(void)
{
	unsigned int last = 33;
	unsigned int fans = 3;
	test_reset_all();
	nvml_fake.temp[0] = 60;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 3);
	for (unsigned int j = 0; j < 3; ++j) {
		T_ASSERT_EQ(nvml_fake.speed_calls[j].device, 0);
		T_ASSERT_EQ(nvml_fake.speed_calls[j].fan, j);
		T_ASSERT_EQ(nvml_fake.speed_calls[j].value, nv_table_temptospeed_med[60]);
	}
	test_free_devices();
	return 0;
}

static int
test_spec_nv_mainloop_max_temp_write(void)
{
	unsigned int last[2] = {33, 33};
	unsigned int fans[2] = {1, 1};
	char *content;
	size_t len = 0;
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 55;
	nvml_fake.temp[1] = 75;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	content = test_read_file(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &len);
	T_ASSERT(content != NULL);
	T_ASSERT_EQ(len, 6);
	T_ASSERT_MEM(content, "75000\n", 6);
	free(content);
	T_ASSERT_EQ(global_temp_old_sz, 6);
	test_pwrite_calls = 0;
	nvml_fake.set_speed_calls = 0;
	test_run_loop(4);
	T_ASSERT_EQ(test_pwrite_calls, 1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	test_free_devices();
	return 0;
}

static int
test_spec_nv_mainloop_immediate_quit(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	struct stat st;
	test_reset_all();
	test_setup_devices(1, &last, &fans);
	nv_quit = 1;
	nv_mainloop();
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 0);
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 0);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &st), 0);
	T_ASSERT_EQ(st.st_size, 0);
	test_free_devices();
	return 0;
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
test_spec_nv_mainloop_fatal_paths(void)
{
	test_reset_all();
	if (test_loop_fatal_case(0) != 0)
		return 1;
	test_reset_all();
	if (test_loop_fatal_case(1) != 0)
		return 1;
	return 0;
}

static int
test_spec_nv_temp_init_success(void)
{
	int fd;
	struct stat st;
	test_reset_all();
	fd = nv_temp_init();
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &st), 0);
	T_ASSERT_EQ(st.st_mode & 0777, 0644);
	close(fd);
	return 0;
}

static int
test_spec_nv_temp_init_open_failure(void)
{
	pid_t pid;
	test_reset_all();
	T_ASSERT_EQ(mkdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, 0755), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_init();
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_init open", pid, EXIT_FAILURE, "nvspeed:");
		rmdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
		return result;
	}
}

static int
test_spec_nv_temp_init_chmod_failure(void)
{
	pid_t pid;
	test_reset_all();
	test_chmod_fail = 1;
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_init();
		_exit(0);
	}
	return test_expect_child("nv_temp_init chmod", pid, EXIT_FAILURE, "can't chmod");
}

static int
test_spec_nv_temp_write_999_boundary(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-write-XXXXXX";
	unsigned int old_len = 0;
	char out[16] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(nv_temp_write(fd, 999, &old_len), 0);
	T_ASSERT_EQ(old_len, 7);
	T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 7);
	T_ASSERT_MEM(out, "999000\n", 7);
	close(fd);
	unlink(path);
	return 0;
}

static int
test_spec_nv_temp_write_ftruncate_failure(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-ftrunc-XXXXXX";
	unsigned int old_len = 0;
	char out[16] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	test_ftruncate_fail = 1;
	T_ASSERT_EQ(nv_temp_write(fd, 100, &old_len), 0);
	test_ftruncate_fail = 0;
	T_ASSERT_EQ(old_len, 7);
	T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 7);
	T_ASSERT_MEM(out, "100000\n", 7);
	close(fd);
	unlink(path);
	return 0;
}

static int
test_spec_nv_temp_write_pwrite_failure(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-pwrite-XXXXXX";
	pid_t pid;
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int old_len = 0;
		int child_fd = open(path, O_WRONLY);
		if (test_child_stderr(TEST_ERR) != 0 || child_fd < 0)
			_exit(77);
		test_pwrite_fail = 1;
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_write(child_fd, 55, &old_len);
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_write pwrite", pid, EXIT_FAILURE, "nvspeed:");
		unlink(path);
		return result;
	}
}

static int
test_spec_nv_puts_len_zero_length(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts0-XXXXXX";
	int fd = mkstemp(path);
	struct stat st;
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, "", 0), 0);
	T_ASSERT_EQ(stat(path, &st), 0);
	T_ASSERT_EQ(st.st_size, 0);
	unlink(path);
	return 0;
}

static int
test_spec_nv_puts_len_excl_collision(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts1-XXXXXX";
	int fd = mkstemp(path);
	char out[8] = {0};
	T_ASSERT(fd >= 0);
	close(fd);
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, "new", 3), -1);
	fd = open(path, O_RDONLY);
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(read(fd, out, sizeof out), 0);
	close(fd);
	unlink(path);
	return 0;
}

static int
test_spec_nv_puts_len_write_and_close_failures(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts2-XXXXXX";
	char out[8] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	test_write_fail = 1;
	test_close_calls = 0;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_TRUNC, "abc", 3), -1);
	T_ASSERT_EQ(test_close_calls, 1);
	test_write_fail = 0;
	test_close_fail = 1;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_TRUNC, "abc", 3), -1);
	test_close_fail = 0;
	T_ASSERT_EQ(test_last_written_len, 3);
	T_ASSERT_MEM(test_last_written, "abc", 3);
	unlink(path);
	(void)out;
	return 0;
}

static int
test_spec_nv_mode_setup_success_curves(void)
{
	char curve_path[256];
	char *content;
	const char *names[3] = {"medium\n", "high\n", "unknown\n"};
	const unsigned char *curves[3] = {nv_table_temptospeed_med, nv_table_temptospeed_high, test_low_curve};
	for (int i = 0; i < 3; ++i) {
		struct stat st;
		test_reset_all();
		snprintf(curve_path, sizeof curve_path, "%s/%s", NVSPEED_PATH, NVSPEED_FILE_CURVE);
		if (i == 2)
			T_ASSERT_EQ(test_write_file(curve_path, names[2]), 0);
		nv_temptospeed = curves[i];
		nv_mode_setup();
		T_ASSERT_EQ(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK), 0);
		T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, 0644), 0);
		content = test_read_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, NULL);
		T_ASSERT(content != NULL);
		T_ASSERT_EQ(content[0], '\0');
		free(content);
		T_ASSERT_EQ(stat(curve_path, &st), 0);
		if (i != 2) {
			content = test_read_file(curve_path, NULL);
			T_ASSERT(content != NULL);
			T_ASSERT_STR(content, names[i]);
			free(content);
		} else {
			content = test_read_file(curve_path, NULL);
			T_ASSERT(content != NULL);
			T_ASSERT_STR(content, "unknown\n");
			free(content);
		}
		T_ASSERT_EQ(st.st_mode & 0777, 0644);
		T_ASSERT_EQ(test_chmod_calls, 1);
		T_ASSERT_STR(test_chmod_last, curve_path);
	}
	return 0;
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
			int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, O_CREAT | O_EXCL | O_WRONLY, 0644);
			if (fd >= 0)
				close(fd);
		} else if (which == 1) {
			nv_mode_cleanup();
			if (sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0555) != 0)
				_exit(79);
		} else if (which == 2) {
			test_write_fail = 1;
		} else {
			test_chmod_fail = 1;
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

static int
test_spec_nv_mode_setup_failure_paths(void)
{
	for (int which = 0; which < 4; ++which) {
		int result;
		test_reset_all();
		result = test_mode_setup_failure_case(which);
		if (which == 1) {
			T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0755), 0);
			mkdir(NVSPEED_PATH, 0755);
		}
		if (result != 0)
			return 1;
	}
	return 0;
}

static int
test_spec_nv_cleanup_side_effects(void)
{
	unsigned int fans[2] = {1, 3};
	unsigned int last[2] = {33, 50};
	test_reset_all();
	nvml_fake_reset();
	test_setup_devices(2, last, fans);
	nv_inited = 1;
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, "55000\n");
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "medium\n");
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, "");
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 4);
	for (unsigned int call = 0; call < 4; ++call) {
		T_ASSERT_EQ(nvml_fake.policy_calls[call].device, call < 1 ? 0 : 1);
		T_ASSERT_EQ(nvml_fake.policy_calls[call].fan, call < 1 ? 0 : call - 1);
		T_ASSERT_EQ(nvml_fake.policy_calls[call].policy,
		            (unsigned int)NVML_FAN_POLICY_TEMPERATURE_CONTINOUS_SW);
	}
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH, F_OK) != 0);
	T_ASSERT(nv != NULL);
	nv = NULL;
	nv_inited = 0;
	return 0;
}

static int
test_spec_nv_cleanup_noinit(void)
{
	test_reset_all();
	nv_inited = 0;
	nv = NULL;
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, "");
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 0);
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) != 0);
	return 0;
}

static int
test_spec_nv_sig_setup_installs_handlers(void)
{
	struct sigaction sa;
	nv_sig_setup();
	T_ASSERT_EQ(sigaction(SIGTERM, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGINT, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGHUP, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	return 0;
}

static int
test_spec_main_cli_modes(void)
{
	const char *args[5][3] = {
		{"nvspeed", "--medium", NULL},
		{"nvspeed", "--high", NULL},
		{"nvspeed", NULL, NULL},
		{"nvspeed", "--medium", "--high"},
		{"nvspeed", "--help", NULL}
	};
	for (int c = 0; c < 5; ++c) {
		int argc = (c == 2) ? 1 : (c == 3 ? 3 : 2);
		int expected_status = (c == 4) ? EXIT_FAILURE : EXIT_SUCCESS;
		const char *expected_stdout = "";
		char *out;
		char *evidence;
		pid_t pid;
		test_reset_all();
		if (c == 0)
			expected_stdout = "nvspeed: using medium fan speed.\n";
		else if (c == 1)
			expected_stdout = "nvspeed: using high fan speed.\n";
		fflush(stdout);
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			fflush(stdout);
			int fd = open(TEST_CLI_STDOUT, O_CREAT | O_TRUNC | O_WRONLY, 0644);
			if (test_child_stderr(TEST_ERR) != 0 || fd < 0)
				_exit(77);
			if (dup2(fd, STDOUT_FILENO) < 0)
				_exit(78);
			close(fd);
			nvml_fake_reset();
			nv_quit = 1;
			(void)spec_main_nvspeed_unused(argc, (char **)args[c]);
			fflush(stdout);
			fd = open(TEST_EVIDENCE, O_CREAT | O_TRUNC | O_WRONLY, 0644);
			if (fd >= 0) {
				const char *mark = nv_temptospeed == nv_table_temptospeed_med ? "medium" :
				                   nv_temptospeed == nv_table_temptospeed_high ? "high" : "default";
				(void)write(fd, mark, strlen(mark));
				close(fd);
			}
			_exit(0);
		}
		{
			char cli_label[32];
			snprintf(cli_label, sizeof cli_label, "main CLI case %d", c);
			if (test_expect_child(cli_label, pid, expected_status,
		                      c == 4 ? "Usage: nvspeed" : NULL) != 0)
				return 1;
		}
		out = test_read_file(TEST_CLI_STDOUT, NULL);
		T_ASSERT(out != NULL);
		if (c == 4) {
			T_ASSERT_EQ(out[0], '\0');
			T_ASSERT(access(TEST_EVIDENCE, F_OK) != 0);
		} else {
			T_ASSERT_STR(out, expected_stdout);
			evidence = test_read_file(TEST_EVIDENCE, NULL);
			T_ASSERT(evidence != NULL);
			T_ASSERT_STR(evidence, c == 1 ? "high" : "medium");
			free(evidence);
		}
		free(out);
	}
	return 0;
}

static int
test_signal_child(int signum)
{
	(void)signum;
	test_reset_all();
	nvml_fake_reset();
	if (test_child_stderr(TEST_ERR) != 0)
		_exit(77);
	nv_sig_setup();
	nv_mode_setup();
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
		             nvml_fake.shutdown_calls, access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) != 0);
		if (write(fd, evidence, (size_t)n) != (ssize_t)n)
			_exit(80);
		close(fd);
	}
	nv = NULL;
	_exit(0);
}

static int
test_spec_signal_lock_integration(void)
{
	int signals[2] = {SIGTERM, SIGINT};
	for (int i = 0; i < 2; ++i) {
		pid_t pid;
		char path[256];
		char *evidence;
		int tries;
		test_reset_all();
		fflush(stdout);
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0)
			test_signal_child(signals[i]);
		snprintf(path, sizeof path, "%s/%s", NVSPEED_PATH, NVSPEED_FILE_LOCK);
		for (tries = 0; tries < 200 && access(path, F_OK) != 0; ++tries) {
			struct timespec pause = {0, 10000000};
			nanosleep(&pause, NULL);
		}
		T_ASSERT(tries < 200);
		T_ASSERT_EQ(kill(pid, signals[i]), 0);
		if (test_expect_child("signal/lock", pid, 0, NULL) != 0)
			return 1;
		evidence = test_read_file(TEST_EVIDENCE, NULL);
		T_ASSERT(evidence != NULL);
		T_ASSERT_STR(evidence, "1 1 1");
		free(evidence);
		T_ASSERT(access(path, F_OK) != 0);
	}
	return 0;
}

static int
test_spec_e2e_temp_enabled(void)
{
	unsigned int last[2] = {33, 33};
	unsigned int fans[2] = {1, 1};
	char *content;
	size_t len = 0;
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 55;
	nvml_fake.temp[1] = 75;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	content = test_read_file(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &len);
	T_ASSERT(content != NULL);
	T_ASSERT_EQ(len, 6);
	T_ASSERT_MEM(content, "75000\n", 6);
	free(content);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 2);
	nv_cleanup();
	nv = NULL;
	nv_inited = 0;
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH, F_OK) != 0);
	return 0;
}

int
main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	(void)sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0755);
	sigaction(SIGTERM, NULL, &saved_term);
	sigaction(SIGINT, NULL, &saved_int);
	sigaction(SIGHUP, NULL, &saved_hup);
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	T_RUN(test_spec_c_utoa_lt3_p_boundaries);
	T_RUN(test_spec_nv_step_all_paths);
	T_RUN(test_spec_macros_value_preserving);
	T_RUN(test_spec_nv_nvmlDeviceGetTemperature_success);
	T_RUN(test_spec_nv_nvmlDeviceGetTemperature_failure);
	T_RUN(test_spec_nv_init_success);
	T_RUN(test_spec_nv_init_failure_paths);
	T_RUN(test_spec_nv_exit_status_and_diagnostics);
	T_RUN(test_spec_nv_mainloop_immediate_increase);
	T_RUN(test_spec_nv_mainloop_unchanged_speed_skip);
	T_RUN(test_spec_nv_mainloop_rampdown);
	T_RUN(test_spec_nv_mainloop_curve_indexing);
	T_RUN(test_spec_nv_mainloop_multi_fan);
	T_RUN(test_spec_nv_mainloop_max_temp_write);
	T_RUN(test_spec_nv_mainloop_immediate_quit);
	T_RUN(test_spec_nv_mainloop_fatal_paths);
	T_RUN(test_spec_nv_temp_init_success);
	T_RUN(test_spec_nv_temp_init_open_failure);
	T_RUN(test_spec_nv_temp_init_chmod_failure);
	T_RUN(test_spec_nv_temp_write_999_boundary);
	T_RUN(test_spec_nv_temp_write_ftruncate_failure);
	T_RUN(test_spec_nv_temp_write_pwrite_failure);
	T_RUN(test_spec_nv_puts_len_zero_length);
	T_RUN(test_spec_nv_puts_len_excl_collision);
	T_RUN(test_spec_nv_puts_len_write_and_close_failures);
	T_RUN(test_spec_nv_mode_setup_success_curves);
	T_RUN(test_spec_nv_mode_setup_failure_paths);
	T_RUN(test_spec_nv_cleanup_side_effects);
	T_RUN(test_spec_nv_cleanup_noinit);
	T_RUN(test_spec_nv_sig_setup_installs_handlers);
	T_RUN(test_spec_main_cli_modes);
	T_RUN(test_spec_signal_lock_integration);
	T_RUN(test_spec_e2e_temp_enabled);
	sigaction(SIGTERM, &saved_term, NULL);
	sigaction(SIGINT, &saved_int, NULL);
	sigaction(SIGHUP, &saved_hup, NULL);
	test_cleanup_paths();
	puts("nvspeed tests: PASS");
	return 0;
}
