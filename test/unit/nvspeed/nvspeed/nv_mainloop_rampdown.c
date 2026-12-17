#define NVSPEED_TEST_MAIN nv_mainloop_rampdown
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_rampdown(void)
{
	unsigned int last;
	unsigned int fans = 1;
	unsigned int cases[5] = {80, 37, 36, 4, 0};
	unsigned int expected[5] = {76, 33, 33, 33, 33};
	for (unsigned int c = 0; c < 5; ++c) {
		test_reset_all();
		last = cases[c];
		nvml_fake.temp[0] = 0;
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
		T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
		T_ASSERT_EQ(nvml_fake.speed_calls[0].value, expected[c]);
		T_ASSERT_EQ(nv[0].speed_last, expected[c]);
		test_free_devices();
	}
	return 0;
}
