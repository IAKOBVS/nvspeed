#define NVSPEED_TEST_MAIN mainloop_temp_failure_no_temp
#include "nvspeed_notemp_fixture.h"

int
test_spec_mainloop_temp_failure_no_temp(void)
{
	pid_t pid;
	nv_mode_cleanup();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(NOTEMP_TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nvml_fake.temp[0] = 60;
		nvml_fake.fail_temp = 1;
		nvml_fake.fail_temp_v = 1;
		nv = calloc(1, sizeof(*nv));
		if (!nv)
			_exit(78);
		nv[0].device = nvml_fake_handle(0);
		nv[0].num_fans = 1;
		nv[0].speed_last = 0;
		nv_device_count = 1;
		nv_inited = 0;
		nv_quit = 0;
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		nv_mainloop();
		_exit(0);
	}
	return test_expect_child("notemp temp failure", pid, EXIT_FAILURE, "nvspeed:");
}
