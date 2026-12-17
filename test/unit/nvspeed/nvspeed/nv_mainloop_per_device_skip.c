#define NVSPEED_TEST_MAIN nv_mainloop_per_device_skip
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_per_device_skip(void)
{
	unsigned int last[2];
	unsigned int fans[2] = {2, 1};
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 60;
	nvml_fake.temp[1] = 60;
	nvml_fake.num_fans[1] = 1;
	last[0] = nv_table_temptospeed_med[60];
	last[1] = 0;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].fan, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_table_temptospeed_med[60]);
	T_ASSERT_EQ(nv[0].speed_last, last[0]);
	T_ASSERT_EQ(nv[1].speed_last, nv_table_temptospeed_med[60]);
	test_free_devices();
	return 0;
}
