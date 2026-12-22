#define NVSPEED_TEST_MAIN temp_output_disabled
#include "nvspeed_notemp_fixture.h"

int
test_spec_temp_output_disabled(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	nv_mode_cleanup();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	nvml_fake_reset();
	nvml_fake.temp[0] = 60;
	nv = calloc(1, sizeof(*nv));
	T_ASSERT(nv != NULL);
	nv[0].device = nvml_fake_handle(0);
	nv[0].num_fans = fans;
	nv[0].speed_last = last;
	nv[0].speed_min = nvml_fake.min_speed;
	nv[0].speed_max = nvml_fake.max_speed;
	nv_device_count = 1;
	nv_inited = 0;
	nv_quit = 0;
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 0;
	nvml_fake.temp_hook = test_stop_after_one_read;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_table_temptospeed_med[60]);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
	nv_cleanup();
	T_ASSERT(nv == NULL);
	nv_inited = 0;
	T_ASSERT(access(NVSPEED_PATH, F_OK) != 0);
	return 0;
}
