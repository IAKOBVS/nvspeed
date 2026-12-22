#define NVSPEED_TEST_MAIN nv_mainloop_set_speed_partial_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_set_speed_partial_failure(void)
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
		nvml_fake.temp[0] = 60;
		nvml_fake.num_fans[0] = 3;
		nvml_fake.fail_set_speed_after = 2;
		nv = calloc(1, sizeof(*nv));
		if (!nv)
			_exit(78);
		nv[0].device = nvml_fake_handle(0);
		nv[0].speed_last = 0;
	nv[0].speed_min = nvml_fake.min_speed;
	nv[0].speed_max = nvml_fake.max_speed;
		nv[0].num_fans = 3;
		nv_device_count = 1;
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		nv_mainloop();
		_exit(0);
	}
	return test_expect_child("mainloop partial speed failure", pid, EXIT_FAILURE, "nvspeed:");
}
