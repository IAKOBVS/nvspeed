#define NVSPEED_TEST_MAIN nv_mainloop_bfs_path_too_long
#define NVSPEED_TEST_LONG_PATH 1
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_bfs_path_too_long(void)
{
#if NVSPEED_TEMP_BFS
	pid_t pid;

	test_reset_all();
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int last = 33;
		unsigned int fans = 1;

		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		test_setup_devices(1, &last, &fans);
		nv_quit = 0;
		nv_mainloop();
		_exit(0);
	}
	return test_expect_child("integration nv_mainloop bfs path too long", pid,
	                         EXIT_FAILURE, "nvspeed:");
#else
	return 0;
#endif
}
