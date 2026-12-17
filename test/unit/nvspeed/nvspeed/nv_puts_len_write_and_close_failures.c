#define NVSPEED_TEST_MAIN nv_puts_len_write_and_close_failures
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_write_and_close_failures(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts2-XXXXXX";
	char out[8] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	test_write_fail = 1;
	test_close_calls = 0;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_TRUNC, "abc", 3), -1);
	T_ASSERT_EQ(test_close_calls, 1);
	test_write_fail = 0;
	test_close_fail = 1;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_TRUNC, "abc", 3), -1);
	test_close_fail = 0;
	T_ASSERT_EQ(test_last_written_len, 3);
	T_ASSERT_MEM(test_last_written, "abc", 3);
	unlink(path);
	(void)out;
	return 0;
}
