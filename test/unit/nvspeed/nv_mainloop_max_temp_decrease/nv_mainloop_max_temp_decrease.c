#define NVSPEED_TEST_MAIN nv_mainloop_max_temp_decrease
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_max_temp_decrease(void)
{
	unsigned int last[2] = {33, 33};
	unsigned int fans[2] = {1, 1};
	int64_t value = -1;
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 60;
	nvml_fake.temp[1] = 100;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 100);
	nvml_fake.temp[1] = 95;
	test_run_loop(4);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 95);
	test_free_devices();
	return 0;
}
