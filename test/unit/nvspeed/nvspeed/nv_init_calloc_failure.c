#define NVSPEED_TEST_MAIN nv_init_calloc_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_init_calloc_failure(void)
{
	pid_t pid;
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		test_calloc_fail = 1;
		(void)nv_init();
		_exit(0);
	}
	return test_expect_child("nv_init calloc", pid, EXIT_FAILURE, "nvspeed:");
}
