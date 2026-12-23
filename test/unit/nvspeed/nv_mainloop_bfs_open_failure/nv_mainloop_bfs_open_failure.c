#define NVSPEED_TEST_MAIN nv_mainloop_bfs_open_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_bfs_open_failure(void)
{
#if NVSPEED_TEMP_BFS
	pid_t pid;
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int last = 33;
		unsigned int fans = 1;
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		rmdir(NVSPEED_PATH);
		test_setup_devices(1, &last, &fans);
		nv_quit = 0;
		nvml_fake.temp_hook = test_stop_after_reads;
		test_stop_at = 1;
		nv_mainloop();
		_exit(0);
	}
	return test_expect_child("nv_mainloop bfs open", pid, EXIT_SUCCESS, "nvspeed:");
#else
	return 0;
#endif
}
