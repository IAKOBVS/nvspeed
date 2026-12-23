#define NVSPEED_TEST_MAIN nv_cleanup_null_devices
#include "nvspeed_fixture.h"

int
test_spec_nv_cleanup_null_devices(void)
{
	test_reset_all();
	nv = NULL;
	nv_inited = 1;
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, ""), 0);
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0);
	nv_inited = 0;
	return 0;
}
