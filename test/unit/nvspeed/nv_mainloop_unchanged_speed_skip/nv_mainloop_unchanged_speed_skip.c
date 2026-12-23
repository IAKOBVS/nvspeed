#define NVSPEED_TEST_MAIN nv_mainloop_unchanged_speed_skip
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_unchanged_speed_skip(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	nvml_fake.temp[0] = 0;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	T_ASSERT_EQ(nv[0].speed_last, 33);
	test_free_devices();
	return 0;
}
