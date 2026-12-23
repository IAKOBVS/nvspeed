#define NVSPEED_TEST_MAIN nv_exit_status_and_diagnostics
#include "nvspeed_fixture.h"

int
test_spec_nv_exit_status_and_diagnostics(void)
{
	for (int with_success = 0; with_success < 2; ++with_success) {
		pid_t pid;
		test_reset_all();
		test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "stale\n");
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			if (test_child_stderr(TEST_ERR) != 0)
				_exit(77);
			errno = 0;
			nv_exit(with_success ? NVML_SUCCESS : NVML_ERROR_UNKNOWN, 0);
			_exit(0);
		}
		/* nv_exit is an error path: it must fail even for NVML_SUCCESS. */
		if (test_expect_child("nv_exit", pid, EXIT_FAILURE,
		                      with_success ? "Success" : "fake nvml error") != 0)
			return 1;
		{
			char *err = test_read_file(TEST_ERR, NULL);
			T_ASSERT(err != NULL);
			T_ASSERT_STR(err, with_success ? "nvspeed: Success\n" : "nvspeed: fake nvml error\n");
			free(err);
		}
		T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	}
	return 0;
}
