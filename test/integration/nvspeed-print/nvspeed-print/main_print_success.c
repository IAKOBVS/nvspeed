#define NVSPEED_TEST_MAIN main_print_success
#include "nvspeed_print_fixture.h"

int
test_spec_main_print_success(void)
{
	const char *names[4] = {"high\n", "medium\n", "unknown\n", ""};
	const unsigned char *curves[4] = {FAN_CURVE_HIGH, FAN_CURVE_MEDIUM, FAN_CURVE_DEFAULT,
	                                 FAN_CURVE_DEFAULT};
	char expected[32768];
	for (unsigned int c = 0; c < 4; ++c) {
		char *output;
		size_t expected_len;
		size_t output_len;
		int saved;
		test_reset_print();
		T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, names[c]), 0);
		expected_len = test_append_curve(expected, sizeof expected, curves[c]);
		T_ASSERT_EQ(test_capture_begin(PRINT_TEST_OUT, &saved), 0);
		T_ASSERT_EQ(NVSPEED_TEST_PRODUCTION_MAIN(), 0);
		test_capture_end(saved);
		output = test_read_file(PRINT_TEST_OUT, &output_len);
		T_ASSERT(output != NULL);
		T_ASSERT_EQ(output_len, expected_len);
		T_ASSERT_MEM(output, expected, expected_len);
		free(output);
	}
	return 0;
}
