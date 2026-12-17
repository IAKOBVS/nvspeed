#define NVSPEED_TEST_MAIN find_curve_truncated_name
#include "nvspeed_print_fixture.h"

int
test_spec_find_curve_truncated_name(void)
{
	char long_name[400];
	char windowed[400];
	test_reset_print();
	memset(long_name, 'x', sizeof long_name - 1);
	long_name[sizeof long_name - 1] = '\0';
	memcpy(long_name, "medium", 6);
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, long_name), 0);
	T_ASSERT(find_curve() == FAN_CURVE_DEFAULT);
	test_reset_print();
	memcpy(windowed, "medium\n", 7);
	memset(windowed + 7, 'x', sizeof windowed - 8);
	windowed[sizeof windowed - 1] = '\0';
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, windowed), 0);
	T_ASSERT(find_curve() == FAN_CURVE_MEDIUM);
	return 0;
}
