#define NVSPEED_TEST_MAIN nv_exit_errno_diagnostics
#include "nvspeed_fixture.h"

static int
test_errno_case(int report_errno)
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
		nv_exit(NVML_ERROR_UNKNOWN, report_errno ? EACCES : 0);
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
		if (report_errno)
			T_ASSERT(strstr(err, "Permission denied") != NULL);
		else
			T_ASSERT(strstr(err, "Permission denied") == NULL);
		T_ASSERT(strstr(err, "fake nvml error") != NULL);
		free(err);
	}
	return 0;
}

int
test_spec_nv_exit_errno_diagnostics(void)
{
	if (test_errno_case(1) != 0)
		return 1;
	return test_errno_case(0);
}
