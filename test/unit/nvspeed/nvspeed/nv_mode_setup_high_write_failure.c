#define NVSPEED_TEST_MAIN nv_mode_setup_high_write_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_high_write_failure(void)
{
	pid_t pid;
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_temptospeed = nv_table_temptospeed_high;
		nv_ret = NVML_ERROR_UNKNOWN;
		test_write_fail = 1;
		nv_mode_setup();
		_exit(0);
	}
	return test_expect_child("nv_mode_setup high write", pid, EXIT_FAILURE, "can't write to");
}
