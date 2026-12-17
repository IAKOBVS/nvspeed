#define NVSPEED_TEST_MAIN find_curve_error_paths
#include "nvspeed_print_fixture.h"

int
test_spec_find_curve_error_paths(void)
{
	if (test_find_curve_error_case(0, "Is the daemon running") != 0)
		return 1;
	if (test_find_curve_error_case(1, "error reading") != 0)
		return 1;
	if (test_find_curve_error_case(2, "error closing") != 0)
		return 1;
	return 0;
}
