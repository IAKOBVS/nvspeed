#define NVSPEED_TEST_MAIN nv_temp_init_chmod_failure
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_init_chmod_failure(void)
{
	pid_t pid;
	test_reset_all();
	test_fchmod_fail = 1;
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_init();
		_exit(0);
	}
	return test_expect_child("nv_temp_init chmod", pid, EXIT_FAILURE, "can't chmod");
}
