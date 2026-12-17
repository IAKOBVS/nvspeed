#define NVSPEED_TEST_MAIN find_curve_selections
#include "nvspeed_print_fixture.h"

int
test_spec_find_curve_selections(void)
{
	struct {
		const char *text;
		const unsigned char *expect;
	} cases[8] = {
		{"medium\n", FAN_CURVE_MEDIUM},
		{"high\n", FAN_CURVE_HIGH},
		{"unknown\n", FAN_CURVE_DEFAULT},
		{"medium", FAN_CURVE_MEDIUM},
		{"", FAN_CURVE_DEFAULT},
		{"high", FAN_CURVE_HIGH},
		{"medium\nextra\n", FAN_CURVE_MEDIUM},
		{"medium \n", FAN_CURVE_DEFAULT}
	};
	for (unsigned int i = 0; i < 8; ++i) {
		test_reset_print();
		T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, cases[i].text), 0);
		T_ASSERT(find_curve() == cases[i].expect);
	}
	return 0;
}
