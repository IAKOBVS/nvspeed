#define NVSPEED_TEST_MAIN nv_temp_bfs_write_busy
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_bfs_write_busy(void)
{
#if NVSPEED_TEMP_BFS
	bfs_writer_ty holder = {0};
	pid_t pid;
	test_reset_all();
	T_ASSERT_EQ(bfs_writer_open(&holder, NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS), 0);
	T_ASSERT_EQ(bfs_write(&holder, 10), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		test_close_temp_writers();
		/* Path only: the next write attaches and finds the flock held. */
		if (bfs_writer_open(&global_bfs_temp, NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS) != 0)
			_exit(78);
		(void)nv_temp_bfs_write(42);
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_bfs_write busy", pid, EXIT_SUCCESS, "nvspeed:");
		bfs_writer_close(&holder);
		return result;
	}
#else
	return 0;
#endif
}
