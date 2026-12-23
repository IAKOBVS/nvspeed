#define NVSPEED_TEST_MAIN nv_init_success
#include "nvspeed_fixture.h"

int
test_spec_nv_init_success(void)
{
	unsigned int fans[2] = {1, 2};
	unsigned int speeds[2] = {33, 50};
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.num_fans[0] = fans[0];
	nvml_fake.num_fans[1] = fans[1];
	nvml_fake.fan_last[0] = speeds[0];
	nvml_fake.fan_last[1] = speeds[1];
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_inited, 1);
	T_ASSERT_EQ(nv_device_count, 2);
	T_ASSERT(nv != NULL);
	T_ASSERT(nv[0].device == nvml_fake_handle(0));
	T_ASSERT(nv[1].device == nvml_fake_handle(1));
	T_ASSERT_EQ(nv[0].num_fans, fans[0]);
	T_ASSERT_EQ(nv[1].num_fans, fans[1]);
	T_ASSERT_EQ(nv[0].speed_last, speeds[0]);
	T_ASSERT_EQ(nv[1].speed_last, speeds[1]);
	T_ASSERT_EQ(nvml_fake.init_calls, 1);
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 0);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
}
