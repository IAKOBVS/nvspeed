#define NVSPEED_TEST_MAIN main_mode_setup_edges
#include "nvspeed_fixture.h"

/* The runtime directory is normally created by test_reset_all, so nv_mode_setup
 * only ever sees EEXIST. Remove it to exercise the mkdir success branch. */
static int
test_mkdir_success(void)
{
	pid_t pid;

	test_reset_all();
	T_ASSERT_EQ(rmdir(NVSPEED_PATH), 0);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_temptospeed = nv_table_temptospeed_med;
		nv_mode_setup();
		_exit(0);
	}
	if (test_expect_child("integration nv_mode_setup mkdir success", pid,
	                      EXIT_SUCCESS, NULL) != 0)
		return 1;
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) == 0);
	return 0;
}

/* A curve that is neither medium nor high skips both metadata writes and only
 * chmods the pre-existing curve file. */
static int
test_custom_curve(void)
{
	int fd;
	pid_t pid;

	test_reset_all();
	fd = open(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_CREAT | O_EXCL | O_WRONLY, 0644);
	T_ASSERT(fd >= 0);
	close(fd);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_temptospeed = test_low_curve;
		nv_mode_setup();
		_exit(0);
	}
	return test_expect_child("integration nv_mode_setup custom curve", pid,
	                         EXIT_SUCCESS, NULL);
}

int
test_spec_main_mode_setup_edges(void)
{
	if (test_mkdir_success() != 0)
		return 1;
	if (test_custom_curve() != 0)
		return 1;
	return 0;
}
