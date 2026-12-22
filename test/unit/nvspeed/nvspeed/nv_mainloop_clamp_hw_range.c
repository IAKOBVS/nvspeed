#define NVSPEED_TEST_MAIN nv_mainloop_clamp_hw_range
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_clamp_hw_range(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	/* The curve asks for more than this fan can deliver. */
	nvml_fake.min_speed = 33;
	nvml_fake.max_speed = 50;
	nvml_fake.temp[0] = 80;
	T_ASSERT(nv_table_temptospeed_med[80] > nvml_fake.max_speed);
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nvml_fake.max_speed);
	T_ASSERT_EQ(nv[0].speed_last, nvml_fake.max_speed);
	test_free_devices();
	return 0;
}
