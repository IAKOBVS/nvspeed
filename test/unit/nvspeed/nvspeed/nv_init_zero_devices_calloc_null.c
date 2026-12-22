#define NVSPEED_TEST_MAIN nv_init_zero_devices_calloc_null
#include "nvspeed_fixture.h"

int
test_spec_nv_init_zero_devices_calloc_null(void)
{
	pid_t pid;

	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nvml_fake.device_count = 0;
		/* C allows calloc(0, n) to return NULL; that is not an error. */
		test_calloc_fail = 1;
		(void)nv_init();
		_exit(0);
	}
	return test_expect_child("nv_init zero-device calloc", pid, EXIT_SUCCESS, NULL);
}
