#define NVSPEED_TEST_MAIN nv_puts_len_zero_length
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_zero_length(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts0-XXXXXX";
	int fd = mkstemp(path);
	struct stat st;
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, "", 0), 0);
	T_ASSERT_EQ(stat(path, &st), 0);
	T_ASSERT_EQ(st.st_size, 0);
	T_ASSERT_EQ(st.st_mode & 0777, 0600);
	unlink(path);
	/* NULL buffer with zero length satisfies the (buf != NULL || len == 0)
	 * assert through its second operand. */
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, NULL, 0), 0);
	T_ASSERT_EQ(stat(path, &st), 0);
	T_ASSERT_EQ(st.st_size, 0);
	unlink(path);
	T_ASSERT_EQ(nv_puts_len(NVSPEED_TEST_TMPDIR "/nvspeed-no-such-dir/file", O_CREAT, "a", 1), -1);
	return 0;
}
