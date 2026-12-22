#define NVSPEED_TEST_MAIN signal_lock_integration
#include "nvspeed_fixture.h"

int
test_spec_signal_lock_integration(void)
{
	int signals[3] = {SIGTERM, SIGINT, SIGHUP};
	for (int i = 0; i < 3; ++i) {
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
		for (tries = 0; tries < 200 && access(TEST_READY, F_OK) != 0; ++tries) {
			struct timespec pause = {0, 10000000};
			nanosleep(&pause, NULL);
		}
		T_ASSERT(tries < 200);
		T_ASSERT(access(path, F_OK) == 0);
		T_ASSERT_EQ(kill(pid, signals[i]), 0);
		if (test_expect_child("signal/lock", pid, 0, NULL) != 0)
			return 1;
		evidence = test_read_file(TEST_EVIDENCE, NULL);
		T_ASSERT(evidence != NULL);
		T_ASSERT_STR(evidence, "1 1 1");
		free(evidence);
		/* The lock file persists; the flock is what gets released. */
		T_ASSERT(access(path, F_OK) == 0);
	}
	return 0;
}
