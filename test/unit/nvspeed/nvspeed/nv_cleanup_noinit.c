#define NVSPEED_TEST_MAIN nv_cleanup_noinit
#include "nvspeed_fixture.h"

int
test_spec_nv_cleanup_noinit(void)
{
	test_reset_all();
	nv_inited = 0;
	nv = NULL;
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, "");
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 0);
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 0);
	/* The lock file persists so every instance locks the same inode. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0);
	return 0;
}
