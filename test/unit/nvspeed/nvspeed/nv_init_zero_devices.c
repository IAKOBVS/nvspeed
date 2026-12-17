#define NVSPEED_TEST_MAIN nv_init_zero_devices
#include "nvspeed_fixture.h"

int
test_spec_nv_init_zero_devices(void)
{
	test_reset_all();
	nvml_fake.device_count = 0;
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_inited, 1);
	T_ASSERT_EQ(nv_device_count, 0);
	T_ASSERT_EQ(nvml_fake.handle_calls, 0);
	T_ASSERT_EQ(nvml_fake.minmax_calls, 0);
	T_ASSERT_EQ(nvml_fake.fanspeed_calls, 0);
	T_ASSERT_EQ(nvml_fake.numfans_calls, 0);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
}
