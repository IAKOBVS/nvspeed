#define NVSPEED_TEST_MAIN nv_mode_setup_insecure_dir
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_insecure_dir(void)
{
	pid_t pid;
	int result;
	test_reset_all();
	T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_PATH, 0777), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_mode_setup();
		_exit(0);
	}
	result = test_expect_child("insecure dir", pid, EXIT_FAILURE, "insecure runtime directory");
	T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_PATH, 0755), 0);
	return result;
}
