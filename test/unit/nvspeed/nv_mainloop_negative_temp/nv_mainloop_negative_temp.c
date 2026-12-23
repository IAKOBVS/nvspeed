#define NVSPEED_TEST_MAIN nv_mainloop_negative_temp
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_negative_temp(void)
{
#if USE_NVML_DEVICEGETTEMPERATUREV
	unsigned int last = 0;
	unsigned int fans = 1;
	int64_t value = -1;
	test_reset_all();
	nvml_fake.device_count = 1;
	/* NVML's temperature field is signed; -1 arrives here as UINT_MAX. */
	nvml_fake.temp[0] = (unsigned int)-1;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	/* A negative reading is clamped to 0: the coldest curve entry is used
	 * (never the hottest / 100% fan) and 0 is published, not UINT_MAX. */
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].value, nv_temptospeed[0]);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 0);
	test_free_devices();
	return 0;
#else
	/* The legacy API reports an unsigned temperature, so the signed
	 * negative reading this test guards cannot be represented there. */
	return 0;
#endif
}
