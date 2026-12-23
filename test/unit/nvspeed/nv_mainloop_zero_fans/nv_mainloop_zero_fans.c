#define NVSPEED_TEST_MAIN nv_mainloop_zero_fans
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_zero_fans(void)
{
	unsigned int last[2] = {0, 0};
	unsigned int fans[2] = {0, 1};
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 60;
	nvml_fake.temp[1] = 60;
	nvml_fake.num_fans[0] = 0;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 1);
	T_ASSERT_EQ(nv[0].speed_last, nv_table_temptospeed_med[60]);
	T_ASSERT_EQ(nv[1].speed_last, nv_table_temptospeed_med[60]);
	test_free_devices();
	return 0;
}
