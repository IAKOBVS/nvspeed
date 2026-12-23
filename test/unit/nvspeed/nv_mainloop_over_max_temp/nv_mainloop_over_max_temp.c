#define NVSPEED_TEST_MAIN nv_mainloop_over_max_temp
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_over_max_temp(void)
{
	unsigned int last[1] = {33};
	unsigned int fans[1] = {1};
	int64_t value = -1;
	test_reset_all();
	nvml_fake.device_count = 1;
	/* Out-of-range whole-degree reading (e.g. a negative sensor value
	 * promoted to unsigned): must not be published verbatim. */
	nvml_fake.temp[0] = 1000;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, last, fans);
	test_run_loop(1);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 999);
	test_free_devices();
	return 0;
}
