#define NVSPEED_TEST_MAIN nv_temp_bfs_write_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_bfs_write_failure(void)
{
#if NVSPEED_TEMP_BFS
	pid_t pid;
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		test_close_temp_writers();
		(void)nv_temp_bfs_write(42);
		_exit(0);
	}
	return test_expect_child("nv_temp_bfs_write", pid, EXIT_FAILURE, "nvspeed:");
#else
	return 0;
#endif
}
