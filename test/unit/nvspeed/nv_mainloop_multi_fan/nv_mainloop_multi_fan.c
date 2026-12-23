#define NVSPEED_TEST_MAIN nv_mainloop_multi_fan
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_multi_fan(void)
{
	unsigned int last = 33;
	unsigned int fans = 3;
	test_reset_all();
	nvml_fake.temp[0] = 60;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 3);
	for (unsigned int j = 0; j < 3; ++j) {
		T_ASSERT_EQ(nvml_fake.speed_calls[j].device, 0);
		T_ASSERT_EQ(nvml_fake.speed_calls[j].fan, j);
		T_ASSERT_EQ(nvml_fake.speed_calls[j].value, nv_table_temptospeed_med[60]);
	}
	test_free_devices();
	return 0;
}
