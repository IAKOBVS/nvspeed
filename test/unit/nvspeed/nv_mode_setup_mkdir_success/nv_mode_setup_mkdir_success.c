#define NVSPEED_TEST_MAIN nv_mode_setup_mkdir_success
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_mkdir_success(void)
{
	test_reset_all();
	T_ASSERT_EQ(rmdir(NVSPEED_PATH), 0);
	nv_temptospeed = nv_table_temptospeed_med;
	nv_mode_setup();
	T_ASSERT_EQ(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK), 0);
	T_ASSERT_EQ(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK), 0);
	return 0;
}
