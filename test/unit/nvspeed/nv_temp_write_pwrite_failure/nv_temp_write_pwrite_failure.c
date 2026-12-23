#define NVSPEED_TEST_MAIN nv_temp_write_pwrite_failure
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_write_pwrite_failure(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-pwrite-XXXXXX";
	pid_t pid;
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int old_len = 0;
		int child_fd = open(path, O_WRONLY);
		if (test_child_stderr(TEST_ERR) != 0 || child_fd < 0)
			_exit(77);
		test_pwrite_fail = 1;
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_write(child_fd, 55, &old_len);
		_exit(0);
	}
	{
		int result = test_expect_child("nv_temp_write pwrite", pid, EXIT_SUCCESS, "nvspeed:");
		unlink(path);
		return result;
	}
}
