#define NVSPEED_TEST_MAIN nv_sig_setup_failure_paths
#include "nvspeed_fixture.h"

int
test_spec_nv_sig_setup_failure_paths(void)
{
	for (unsigned int which = 1; which <= 5; ++which) {
		pid_t pid;
		test_reset_all();
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			if (test_child_stderr(TEST_ERR) != 0)
				_exit(77);
			nv_ret = NVML_ERROR_UNKNOWN;
			test_signal_calls = 0;
			test_signal_fail_at = (int)which;
			nv_sig_setup();
			_exit(0);
		}
		if (test_expect_child("nv_sig_setup failure", pid, EXIT_FAILURE, "nvspeed:") != 0)
			return 1;
	}
	return 0;
}
