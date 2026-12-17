#define NVSPEED_TEST_MAIN nv_init_failure_paths
#include "nvspeed_fixture.h"

int
test_spec_nv_init_failure_paths(void)
{
	for (int which = 0; which < 7; ++which) {
		test_reset_all();
		if (test_init_failure_case(which) != 0)
			return 1;
	}
	return 0;
}
