#define NVSPEED_TEST_MAIN nv_mode_setup_failure_paths
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_failure_paths(void)
{
	for (int which = 0; which < 4; ++which) {
		int result;
		test_reset_all();
		result = test_mode_setup_failure_case(which);
		if (which == 1) {
			T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_TEST_TMPDIR, 0755), 0);
			mkdir(NVSPEED_PATH, 0755);
		}
		if (result != 0)
			return 1;
	}
	return 0;
}
