#define NVSPEED_TEST_MAIN print_table_exact_output
#include "nvspeed_print_fixture.h"

int
test_spec_print_table_exact_output(void)
{
	unsigned char table[LEN(nv_table_temptospeed_med)];
	char expected[32768];
	char *output;
	size_t expected_len;
	size_t output_len;
	int saved;
	test_reset_print();
	memcpy(table, nv_table_temptospeed_med, sizeof table);
	table[0] = 0;
	table[9] = 9;
	table[10] = 10;
	table[99] = 99;
	table[100] = 100;
	expected_len = test_append_curve(expected, sizeof expected, table);
	T_ASSERT_EQ(test_capture_begin(PRINT_TEST_OUT, &saved), 0);
	print_table(table);
	test_capture_end(saved);
	output = test_read_file(PRINT_TEST_OUT, &output_len);
	T_ASSERT(output != NULL);
	T_ASSERT_EQ(output_len, expected_len);
	T_ASSERT_MEM(output, expected, expected_len);
	if (test_expect_boundary_rows(output) != 0) {
		free(output);
		return 1;
	}
	free(output);
	return 0;
}
