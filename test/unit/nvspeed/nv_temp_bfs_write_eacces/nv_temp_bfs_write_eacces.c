#define NVSPEED_TEST_MAIN nv_temp_bfs_write_eacces
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_bfs_write_eacces(void)
{
#if NVSPEED_TEMP_BFS
	char path[] = NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS;
	pid_t pid;
	test_reset_all();
	T_ASSERT_EQ(test_write_file(path, ""), 0);
	T_ASSERT_EQ(chmod(path, 0), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		test_close_temp_writers();
		if (bfs_writer_open(&global_bfs_temp, path) != 0)
			_exit(78);
		(void)nv_temp_bfs_write(42);
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_bfs_write eacces", pid, EXIT_SUCCESS, "nvspeed:");
		(void)chmod(path, 0600);
		(void)unlink(path);
		return result;
	}
#else
	return 0;
#endif
}
