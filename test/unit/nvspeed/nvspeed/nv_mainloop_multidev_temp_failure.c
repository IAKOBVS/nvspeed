#define NVSPEED_TEST_MAIN nv_mainloop_multidev_temp_failure
#include "nvspeed_fixture.h"

static void
test_record_partial_state(void)
{
#if USE_NVML_DEVICEGETTEMPERATUREV
	if (nvml_fake.get_temp_v_calls == 2) {
#else
	if (nvml_fake.get_temp_calls == 2) {
#endif
		int fd = open(TEST_EVIDENCE, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		char text[32];
		int n;
		if (fd < 0)
			return;
		n = snprintf(text, sizeof text, "%u %u", nvml_fake.set_speed_calls,
		             nvml_fake.speed_calls[0].device);
		if (write(fd, text, (size_t)n) < 0) {
			close(fd);
			return;
		}
		close(fd);
	}
}

int
test_spec_nv_mainloop_multidev_temp_failure(void)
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
		nvml_fake.device_count = 2;
		nvml_fake.temp[0] = 60;
		nvml_fake.temp[1] = 70;
		nvml_fake.num_fans[0] = 1;
		nvml_fake.num_fans[1] = 1;
#if USE_NVML_DEVICEGETTEMPERATUREV
		nvml_fake.fail_temp_v_after = 1;
#else
		nvml_fake.fail_temp_after = 1;
#endif
		nvml_fake.temp_hook = test_record_partial_state;
		nv = calloc(2, sizeof(*nv));
		if (!nv)
			_exit(78);
		for (unsigned int i = 0; i < 2; ++i) {
			nv[i].device = nvml_fake_handle(i);
			nv[i].speed_last = 0;
			nv[i].speed_min = nvml_fake.min_speed;
			nv[i].speed_max = nvml_fake.max_speed;
			nv[i].num_fans = 1;
		}
		nv_device_count = 2;
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		nv_mainloop();
		_exit(0);
	}
	if (test_expect_child("mainloop multidev temp failure", pid, EXIT_FAILURE, "nvspeed:") != 0)
		return 1;
	{
		char *evidence = test_read_file(TEST_EVIDENCE, NULL);
		T_ASSERT(evidence != NULL);
		T_ASSERT_STR(evidence, "1 0");
		free(evidence);
	}
	return 0;
}
