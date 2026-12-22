#define NVSPEED_TEST_MAIN multi_device_no_temp_output
#include "nvspeed_notemp_fixture.h"

static unsigned int test_reads;

static void
test_stop_after_two_reads(void)
{
	if (++test_reads >= 2)
		nv_quit = 1;
}

int
test_spec_multi_device_no_temp_output(void)
{
	nv_mode_cleanup();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	nvml_fake_reset();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 40;
	nvml_fake.temp[1] = 70;
	nvml_fake.num_fans[0] = 1;
	nvml_fake.num_fans[1] = 2;
	nv = calloc(2, sizeof(*nv));
	T_ASSERT(nv != NULL);
	for (unsigned int i = 0; i < 2; ++i) {
		nv[i].device = nvml_fake_handle(i);
		nv[i].num_fans = nvml_fake.num_fans[i];
		nv[i].speed_last = 0;
		nv[i].speed_min = nvml_fake.min_speed;
		nv[i].speed_max = nvml_fake.max_speed;
	}
	nv_device_count = 2;
	nv_inited = 0;
	nv_quit = 0;
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 0;
	test_reads = 0;
	nvml_fake.temp_hook = test_stop_after_two_reads;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 3);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].fan, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_table_temptospeed_med[40]);
	T_ASSERT_EQ(nvml_fake.speed_calls[1].device, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[1].fan, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[2].device, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[2].fan, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[1].value, nv_table_temptospeed_med[70]);
	T_ASSERT_EQ(nvml_fake.speed_calls[2].value, nv_table_temptospeed_med[70]);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
	nv_cleanup();
	T_ASSERT(nv == NULL);
	nv_inited = 0;
	return 0;
}
