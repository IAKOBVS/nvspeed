#define NVSPEED_TEST_MAIN nv_temp_init_open_failure
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_init_open_failure(void)
{
	pid_t pid;
	test_reset_all();
	T_ASSERT_EQ(mkdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, 0755), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_init();
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_init open", pid, EXIT_FAILURE, "nvspeed:");
		rmdir(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
		return result;
	}
}
