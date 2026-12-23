#define NVSPEED_TEST_MAIN nv_mainloop_fatal_paths
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_fatal_paths(void)
{
	test_reset_all();
	if (test_loop_fatal_case(0) != 0)
		return 1;
	test_reset_all();
	if (test_loop_fatal_case(1) != 0)
		return 1;
	return 0;
}
