#define NVSPEED_TEST_MAIN nv_init_fanless_device
#include "nvspeed_fixture.h"

int
test_spec_nv_init_fanless_device(void)
{
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.num_fans[0] = 1;
	nvml_fake.unsupported_mask = 1u << 1;
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_device_count, 2);
	T_ASSERT_EQ(nv[0].num_fans, 1);
	T_ASSERT_EQ(nv[1].num_fans, 0);
	nvml_fake.temp[0] = 60;
	nvml_fake.temp[1] = 70;
	test_run_loop(2);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
	T_ASSERT_EQ(nvml_fake.speed_calls[0].device, 0);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
}
