#define NVSPEED_TEST_MAIN nv_mode_setup_lock_open_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_lock_open_failure(void)
{
	pid_t pid;
	int result;
	test_reset_all();
	T_ASSERT_EQ(mkdir(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, 0755), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_mode_setup();
		_exit(0);
	}
	result = test_expect_child("lock open", pid, EXIT_FAILURE, "can't open");
	rmdir(NVSPEED_PATH "/" NVSPEED_FILE_LOCK);
	return result;
}
