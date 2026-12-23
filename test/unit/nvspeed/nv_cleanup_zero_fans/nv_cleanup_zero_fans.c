#define NVSPEED_TEST_MAIN nv_cleanup_zero_fans
#include "nvspeed_fixture.h"

int
test_spec_nv_cleanup_zero_fans(void)
{
	unsigned int last[2] = {33, 44};
	unsigned int fans[2] = {0, 0};
	test_reset_all();
	test_setup_devices(2, last, fans);
	nv_inited = 1;
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, ""), 0);
	nv_cleanup();
	/* No fans to restore, but NVML is still shut down and the array freed. */
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 0);
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	T_ASSERT_EQ(nv_device_count, 0);
	T_ASSERT(nv == NULL);
	nv_inited = 0;
	return 0;
}
