#define NVSPEED_TEST_MAIN nv_mainloop_publish_zero_temp
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_publish_zero_temp(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int64_t value = -1;
	test_reset_all();
	nvml_fake.device_count = 1;
	nvml_fake.temp[0] = 0;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	/* Regression: the first sample must be published even at 0 degrees C. */
	test_run_loop(1);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 0);
	test_free_devices();
	return 0;
}
