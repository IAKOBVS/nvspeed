#define NVSPEED_TEST_MAIN nv_mainloop_max_temp_write
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_max_temp_write(void)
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
	/* Unchanged temperature: no fan updates, counter keeps its value. */
	nvml_fake.set_speed_calls = 0;
	test_run_loop(4);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 75);
	/* A new maximum is published. */
	nvml_fake.temp[1] = 80;
	test_run_loop(6);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 80);
	test_free_devices();
	return 0;
}
