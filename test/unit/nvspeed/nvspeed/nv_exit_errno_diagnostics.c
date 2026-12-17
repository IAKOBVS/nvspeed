#define NVSPEED_TEST_MAIN nv_exit_errno_diagnostics
#include "nvspeed_fixture.h"

int
test_spec_nv_exit_errno_diagnostics(void)
{
	pid_t pid;
	test_reset_all();
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		errno = EACCES;
		nv_exit(NVML_ERROR_UNKNOWN);
		_exit(0);
	}
	{
		int status = 0;
		char *err;
		T_ASSERT_EQ(waitpid(pid, &status, 0), pid);
		T_ASSERT(WIFEXITED(status));
		T_ASSERT_EQ(WEXITSTATUS(status), EXIT_FAILURE);
		err = test_read_file(TEST_ERR, NULL);
		T_ASSERT(err != NULL);
		T_ASSERT(strstr(err, "Permission denied") != NULL);
		T_ASSERT(strstr(err, "fake nvml error") != NULL);
		free(err);
	}
	return 0;
}
