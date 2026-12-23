#define NVSPEED_TEST_MAIN nv_mainloop_clamp_hw_min_range
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_clamp_hw_min_range(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	/* The curve asks for less than this fan can deliver. */
	nvml_fake.min_speed = 60;
	nvml_fake.max_speed = 100;
	nvml_fake.temp[0] = 20;
	T_ASSERT(nv_table_temptospeed_med[20] < nvml_fake.min_speed);
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nvml_fake.min_speed);
	T_ASSERT_EQ(nv[0].speed_last, nvml_fake.min_speed);
	test_free_devices();
	return 0;
}
