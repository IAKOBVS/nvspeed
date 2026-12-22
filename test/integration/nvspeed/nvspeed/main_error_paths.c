#define NVSPEED_TEST_MAIN main_error_paths
#include "nvspeed_fixture.h"

enum {
	ERR_HIGH_CURVE,
	ERR_CHMOD,
	ERR_MKDIR,
	ERR_INIT_COUNT,
	ERR_INIT_CALLOC,
	ERR_INIT_MINMAX,
	ERR_INIT_FANSPEED,
	ERR_INIT_NUMFANS,
	ERR_INIT_STEPDOWN,
	ERR_BFS_OPEN,
	ERR_RESTORE_POLICY,
	ERR_CLEANUP_NO_DEVICES,
	ERR_PUTS_WRITE,
	ERR_PUTS_CLOSE,
	ERR_SIG_TERM,
	ERR_SIG_INT,
	ERR_SIG_HUP
};

static void
test_error_child(int which)
{
	const char *argv_none[] = {"nvspeed", NULL};
	const char *argv_high[] = {"nvspeed", "--high", NULL};
	unsigned int last = 33;
	unsigned int fans = 1;

	if (test_child_stderr(TEST_ERR) != 0)
		_exit(77);
	nvml_fake_reset();
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 0;
	switch (which) {
	case ERR_HIGH_CURVE:
		(void)NVSPEED_TEST_PRODUCTION_MAIN(2, (char **)argv_high);
		break;
	case ERR_CHMOD:
		test_fchmod_fail = 1;
		(void)NVSPEED_TEST_PRODUCTION_MAIN(1, (char **)argv_none);
		break;
	case ERR_MKDIR:
		(void)NVSPEED_TEST_PRODUCTION_MAIN(1, (char **)argv_none);
		break;
	case ERR_INIT_COUNT:
		nv_temptospeed = nv_table_temptospeed_med;
		nvml_fake.fail_count = 1;
		(void)nv_init();
		break;
	case ERR_INIT_CALLOC:
		nv_temptospeed = nv_table_temptospeed_med;
		test_calloc_fail = 1;
		(void)nv_init();
		break;
	case ERR_INIT_MINMAX:
		nv_temptospeed = nv_table_temptospeed_med;
		nvml_fake.fail_minmax = 1;
		(void)nv_init();
		break;
	case ERR_INIT_FANSPEED:
		nv_temptospeed = nv_table_temptospeed_med;
		nvml_fake.fail_fanspeed = 1;
		(void)nv_init();
		break;
	case ERR_INIT_NUMFANS:
		nv_temptospeed = nv_table_temptospeed_med;
		nvml_fake.fail_numfans = 1;
		(void)nv_init();
		break;
	case ERR_INIT_STEPDOWN:
		nvml_fake.min_speed = 0;
		nv_temptospeed = test_low_curve;
		(void)nv_init();
		break;
	case ERR_BFS_OPEN:
		nv_temptospeed = nv_table_temptospeed_med;
		test_setup_devices(1, &last, &fans);
		nvml_fake.temp_hook = test_stop_after_reads;
		test_temp_reads = 0;
		test_stop_at = 1;
		nv_quit = 0;
		nv_mainloop();
		break;
	case ERR_RESTORE_POLICY:
		nvml_fake.fail_set_policy = 1;
		test_setup_devices(1, &last, &fans);
		nv_inited = 1;
		nv_cleanup();
		break;
	case ERR_CLEANUP_NO_DEVICES:
		nv = NULL;
		nv_device_count = 0;
		nv_inited = 1;
		nv_cleanup();
		break;
	case ERR_PUTS_WRITE:
		test_write_fail = 1;
		if (nv_puts_len(NVSPEED_PATH "/nvspeed-puts", O_CREAT, "abc", 3) != -1)
			_exit(1);
		unlink(NVSPEED_PATH "/nvspeed-puts");
		break;
	case ERR_PUTS_CLOSE:
		test_close_fail = 1;
		if (nv_puts_len(NVSPEED_PATH "/nvspeed-puts", O_CREAT, "abc", 3) != -1)
			_exit(1);
		unlink(NVSPEED_PATH "/nvspeed-puts");
		break;
	case ERR_SIG_TERM:
	case ERR_SIG_INT:
	case ERR_SIG_HUP:
		test_signal_fail_at = which - ERR_SIG_TERM + 1;
		nv_sig_setup();
		break;
	default:
		_exit(78);
	}
	_exit(0);
}

static int
test_error_case(int which, const char *needle)
{
	pid_t pid;

	test_reset_all();
	if (which == ERR_HIGH_CURVE) {
		int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_CREAT | O_EXCL | O_WRONLY, 0644);
		T_ASSERT(fd >= 0);
		close(fd);
	} else if (which == ERR_BFS_OPEN) {
		(void)rmdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
		T_ASSERT_EQ(mkdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, 0755), 0);
	}
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0)
		test_error_child(which);
	{
		char label[64];
		int result;
		snprintf(label, sizeof label, "integration error path %d", which);
		/* A failed IPC publish is logged but no longer fatal (F9). */
		result = test_expect_child(label, pid,
		                            which == ERR_BFS_OPEN ? EXIT_SUCCESS : EXIT_FAILURE,
		                            needle);
		if (which == ERR_BFS_OPEN)
			(void)rmdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
		return result;
	}
}

static int
test_mkdir_failure(void)
{
	pid_t pid;
	int status = 0;
	char *err;

	test_reset_all();
	{
		int fd = open(TEST_ERR, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		T_ASSERT(fd >= 0);
		close(fd);
	}
	T_ASSERT_EQ(rmdir(NVSPEED_PATH), 0);
	T_ASSERT_EQ(chmod(NVSPEED_TEST_TMPDIR, 0555), 0);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0)
		test_error_child(ERR_MKDIR);
	T_ASSERT_EQ(waitpid(pid, &status, 0), pid);
	T_ASSERT_EQ(chmod(NVSPEED_TEST_TMPDIR, 0755), 0);
	T_ASSERT(WIFEXITED(status));
	T_ASSERT_EQ(WEXITSTATUS(status), EXIT_FAILURE);
	err = test_read_file(TEST_ERR, NULL);
	T_ASSERT(err != NULL);
	T_ASSERT(strstr(err, "can't mkdir") != NULL);
	free(err);
	return 0;
}

int
test_spec_main_error_paths(void)
{
	if (test_error_case(ERR_HIGH_CURVE, "can't write to") != 0)
		return 1;
	if (test_error_case(ERR_CHMOD, "can't chmod") != 0)
		return 1;
	if (test_mkdir_failure() != 0)
		return 1;
	if (test_error_case(ERR_INIT_COUNT, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_INIT_CALLOC, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_INIT_MINMAX, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_INIT_FANSPEED, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_INIT_NUMFANS, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_INIT_STEPDOWN, "STEPDOWN_MAX") != 0)
		return 1;
	if (test_error_case(ERR_BFS_OPEN, "nvspeed:") != 0)
		return 1;

	test_reset_all();
	{
		pid_t pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0)
			test_error_child(ERR_RESTORE_POLICY);
		if (test_expect_child("restore policy failure", pid, EXIT_SUCCESS,
		                      "failed to restore fan policy") != 0)
			return 1;
	}
	test_reset_all();
	{
		pid_t pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0)
			test_error_child(ERR_CLEANUP_NO_DEVICES);
		if (test_expect_child("cleanup without devices", pid, EXIT_SUCCESS, NULL) != 0)
			return 1;
	}
	test_reset_all();
	{
		pid_t pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0)
			test_error_child(ERR_PUTS_WRITE);
		if (test_expect_child("puts write failure", pid, EXIT_SUCCESS, NULL) != 0)
			return 1;
	}
	test_reset_all();
	{
		pid_t pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0)
			test_error_child(ERR_PUTS_CLOSE);
		if (test_expect_child("puts close failure", pid, EXIT_SUCCESS, NULL) != 0)
			return 1;
	}
	if (test_error_case(ERR_SIG_TERM, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_SIG_INT, "nvspeed:") != 0)
		return 1;
	if (test_error_case(ERR_SIG_HUP, "nvspeed:") != 0)
		return 1;
	return 0;
}
