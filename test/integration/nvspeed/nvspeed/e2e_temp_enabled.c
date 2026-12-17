#define NVSPEED_TEST_MAIN e2e_temp_enabled
#include "nvspeed_fixture.h"

int
test_spec_e2e_temp_enabled(void)
{
	unsigned int last[2] = {33, 33};
	unsigned int fans[2] = {1, 1};
	int64_t value = -1;
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 55;
	nvml_fake.temp[1] = 75;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 75);
	/* The legacy text backend is off by default. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 2);
	nv_cleanup();
	nv = NULL;
	nv_inited = 0;
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH, F_OK) != 0);
	return 0;
}
