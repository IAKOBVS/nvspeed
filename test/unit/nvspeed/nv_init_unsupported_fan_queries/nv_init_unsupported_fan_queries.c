#define NVSPEED_TEST_MAIN nv_init_unsupported_fan_queries
#include "nvspeed_fixture.h"

int
test_spec_nv_init_unsupported_fan_queries(void)
{
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.num_fans[0] = 2;
	nvml_fake.num_fans[1] = 1;
	/* Device 0: fan speed query unsupported, fan count query still works.
	 * Device 1: fan count query unsupported. */
	nvml_fake.unsupported_fanspeed_mask = 1u << 0;
	nvml_fake.unsupported_numfans_mask = 1u << 1;
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_device_count, 2);
	/* Device 0 is skipped before the fan count query: num_fans stays 0. */
	T_ASSERT_EQ(nv[0].num_fans, 0);
	/* Device 1 reports no fans: treated as fanless, not a fatal error. */
	T_ASSERT_EQ(nv[1].num_fans, 0);
	T_ASSERT_EQ(nvml_fake.fanspeed_calls, 2);
	T_ASSERT_EQ(nvml_fake.numfans_calls, 1);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
}
