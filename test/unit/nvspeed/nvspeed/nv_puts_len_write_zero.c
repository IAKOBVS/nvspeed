#define NVSPEED_TEST_MAIN nv_puts_len_write_zero
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_write_zero(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts1-XXXXXX";
	struct stat st;
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	test_reset_all();
	test_write_zero = 1;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_TRUNC, "abc", 3), -1);
	/* A zero-length write is a failure; the fd must still be closed. */
	T_ASSERT_EQ(test_write_calls, 1);
	T_ASSERT_EQ(test_close_calls, 1);
	T_ASSERT_EQ(stat(path, &st), 0);
	T_ASSERT_EQ(st.st_size, 0);
	test_write_zero = 0;
	unlink(path);
	return 0;
}
