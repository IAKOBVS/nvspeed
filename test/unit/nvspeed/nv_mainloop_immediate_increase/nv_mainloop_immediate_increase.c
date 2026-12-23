#define NVSPEED_TEST_MAIN nv_mainloop_immediate_increase
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_immediate_increase(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	nvml_fake.temp[0] = 60;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
#if USE_NVML_DEVICEGETTEMPERATUREV
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 1);
#else
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 1);
#endif
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].fan, 0);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_table_temptospeed_med[60]);
	T_ASSERT_EQ(nv[0].speed_last, nv_table_temptospeed_med[60]);
	test_free_devices();
	return 0;
}
