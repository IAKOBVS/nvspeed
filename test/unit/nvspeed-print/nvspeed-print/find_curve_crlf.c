#define NVSPEED_TEST_MAIN find_curve_crlf
#include "nvspeed_print_fixture.h"

int
test_spec_find_curve_crlf(void)
{
	test_reset_print();
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "medium\r\n"), 0);
	/* Only the trailing '\n' is stripped, leaving "medium\r": unknown name. */
	T_ASSERT(find_curve() == FAN_CURVE_DEFAULT);
	return 0;
}
