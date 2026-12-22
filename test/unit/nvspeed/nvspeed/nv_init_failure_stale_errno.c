#define NVSPEED_TEST_MAIN nv_init_failure_stale_errno
#include "nvspeed_fixture.h"

int
test_spec_nv_init_failure_stale_errno(void)
{
	pid_t pid;
	test_reset_all();
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nvml_fake.fail_init = 1;
		errno = EACCES;
		(void)nv_init();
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
		T_ASSERT(strstr(err, "fake nvml error") != NULL);
		T_ASSERT(strstr(err, "Permission denied") == NULL);
		free(err);
	}
	return 0;
}
