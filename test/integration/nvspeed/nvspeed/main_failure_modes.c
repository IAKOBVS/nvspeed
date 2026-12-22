#define NVSPEED_TEST_MAIN main_failure_modes
#include "nvspeed_fixture.h"

static void
test_quit_after_read(void)
{
	nv_quit = 1;
}

/* Drive the real entry point into its fatal paths so process-level exit,
 * cleanup and diagnostics are covered end to end. */
static int
test_main_failure(int which)
{
	const char *argv_none[] = {"nvspeed", NULL};
	const char *argv_medium[] = {"nvspeed", "--medium", NULL};
	char label[48];
	pid_t pid;

	test_reset_all();
	switch (which) {
	case 0: {
		int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, O_CREAT | O_EXCL | O_WRONLY, 0644);
		T_ASSERT(fd >= 0);
		close(fd);
		break;
	}
	case 1: {
		int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_CREAT | O_EXCL | O_WRONLY, 0644);
		T_ASSERT(fd >= 0);
		close(fd);
		break;
	}
	case 3:
		T_ASSERT_EQ(mkdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, 0755), 0);
		break;
	default:
		break;
	}
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		int null_fd = open("/dev/null", O_WRONLY);
		if (test_child_stderr(TEST_ERR) != 0 || null_fd < 0)
			_exit(77);
		if (dup2(null_fd, STDOUT_FILENO) < 0)
			_exit(78);
		close(null_fd);
		nvml_fake_reset();
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		if (which == 0) {
			int lock_fd = open(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, O_RDWR);
			if (lock_fd < 0 || flock(lock_fd, LOCK_EX | LOCK_NB) != 0)
				_exit(79);
		}
		switch (which) {
		case 2:
			nvml_fake.fail_init = 1;
			break;
		case 3:
			nvml_fake.temp_hook = test_quit_after_read;
			break;
		case 4:
			nvml_fake.fail_handle = 1;
			break;
		case 5:
			nvml_fake.fan_last[0] = 0;
			nvml_fake.temp[0] = 100;
			nvml_fake.temp_hook = test_quit_after_read;
			nvml_fake.fail_set_speed = 1;
			break;
		case 6:
			nvml_fake.fail_temp = 1;
			nvml_fake.fail_temp_v = 1;
			break;
		default:
			break;
		}
		(void)NVSPEED_TEST_PRODUCTION_MAIN(which == 1 ? 2 : 1,
		                                   (char **)(which == 1 ? argv_medium : argv_none));
		_exit(0);
	}
	snprintf(label, sizeof label, "main failure %d", which);
	{
		/* A failed IPC publish is logged but no longer fatal (F9). */
		int result = test_expect_child(label, pid,
		                               which == 3 ? EXIT_SUCCESS : EXIT_FAILURE,
		                               which == 0 ? "another instance" :
		                               which == 1 ? "can't write to" : "nvspeed:");
		if (which == 3)
			(void)rmdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
		return result;
	}
}

int
test_spec_main_failure_modes(void)
{
	for (int which = 0; which < 7; ++which) {
		if (test_main_failure(which) != 0)
			return 1;
	}
	return 0;
}
