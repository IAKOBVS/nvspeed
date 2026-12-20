#define NVSPEED_TEST_MAIN main_print_success_unit
#include "nvspeed_print_fixture.h"

int
test_spec_main_print_success_unit(void)
{
	char expected[65536];
	char *output;
	size_t expected_len;
	size_t output_len;
	int saved;
	test_reset_print();
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "medium\n"), 0);
	expected_len = test_append_curve(expected, sizeof expected, nv_table_temptospeed_med);
	T_ASSERT_EQ(test_capture_begin(PRINT_TEST_OUT, &saved), 0);
	T_ASSERT_EQ(NVSPEED_TEST_PRODUCTION_MAIN(), 0);
	test_capture_end(saved);
	output = test_read_file(PRINT_TEST_OUT, &output_len);
	T_ASSERT(output != NULL);
	T_ASSERT_EQ(output_len, expected_len);
	T_ASSERT_MEM(output, expected, expected_len);
	free(output);
	return 0;
}
