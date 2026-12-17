#define NVSPEED_TEST_MAIN print_table_out_of_range_speed
#include "nvspeed_print_fixture.h"

int
test_spec_print_table_out_of_range_speed(void)
{
	unsigned char table[LEN(nv_table_temptospeed_med)];
	char expected[32768];
	char *output;
	size_t expected_len = 0;
	size_t output_len;
	int saved;
	test_reset_print();
	memcpy(table, nv_table_temptospeed_med, sizeof table);
	table[49] = 101;
	table[50] = 200;
	table[51] = 255;
	for (unsigned int i = 0; i < LEN(nv_table_temptospeed_med); ++i) {
		unsigned int speed = table[i];
		if (speed > 100) {
			const char *space = i <= 9 ? "  " : i <= 99 ? " " : "";
			expected_len += (size_t)snprintf(expected + expected_len, sizeof expected - expected_len,
			                                "%s%uc ", space, i);
			memset(expected + expected_len, '-', 101);
			expected_len += 101;
			expected[expected_len++] = '\n';
		} else {
			unsigned int after = speed <= 9 ? 97 - speed : speed <= 96 ? 96 - speed : 0;
			expected_len = test_append_row(expected, expected_len, sizeof expected, i, speed,
			                               speed, after);
		}
	}
	memcpy(expected + expected_len, test_footer, sizeof test_footer);
	expected_len += sizeof test_footer - 1;
	T_ASSERT_EQ(test_capture_begin(PRINT_TEST_OUT, &saved), 0);
	print_table(table);
	test_capture_end(saved);
	output = test_read_file(PRINT_TEST_OUT, &output_len);
	T_ASSERT(output != NULL);
	T_ASSERT_EQ(output_len, expected_len);
	T_ASSERT_MEM(output, expected, expected_len);
	free(output);
	return 0;
}
