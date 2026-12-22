#define NVSPEED_TEST_MAIN stale_lock_takeover
#include "nvspeed_fixture.h"

int
test_spec_stale_lock_takeover(void)
{
	pid_t pid;
	int status = 0;
	int tries;
	char lock_path[256];
	char curve_path[256];
	char *content;

	test_reset_all();
	snprintf(lock_path, sizeof lock_path, "%s/%s", NVSPEED_PATH, NVSPEED_FILE_LOCK);
	snprintf(curve_path, sizeof curve_path, "%s/%s", NVSPEED_PATH, NVSPEED_FILE_CURVE);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		int ready_fd;
		nv_temptospeed = nv_table_temptospeed_med;
		nv_mode_setup();
		ready_fd = open(TEST_READY, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		if (ready_fd < 0)
			_exit(81);
		close(ready_fd);
		for (;;) {
			struct timespec pause = {1, 0};
			nanosleep(&pause, NULL);
		}
	}
	for (tries = 0; tries < 200 && access(TEST_READY, F_OK) != 0; ++tries) {
		struct timespec pause = {0, 10000000};
		nanosleep(&pause, NULL);
	}
	T_ASSERT(tries < 200);
	T_ASSERT(access(lock_path, F_OK) == 0);
	T_ASSERT_EQ(kill(pid, SIGKILL), 0);
	T_ASSERT_EQ(waitpid(pid, &status, 0), pid);
	T_ASSERT(WIFSIGNALED(status));
	T_ASSERT_EQ(WTERMSIG(status), SIGKILL);
	/* SIGKILL skips cleanup: the lock file remains without a live holder. */
	T_ASSERT(access(lock_path, F_OK) == 0);
	/* The kernel dropped the dead process's flock, so a new instance starts
	 * and replaces the stale curve metadata instead of being rejected. */
	nv_temptospeed = nv_table_temptospeed_high;
	nv_mode_setup();
	T_ASSERT_EQ(access(lock_path, F_OK), 0);
	content = test_read_file(curve_path, NULL);
	T_ASSERT(content != NULL);
	T_ASSERT_STR(content, "high\n");
	free(content);
	nv_mode_cleanup();
	/* Cleanup leaves the lock file in place; only the flock is released. */
	T_ASSERT(access(lock_path, F_OK) == 0);
	return 0;
}
