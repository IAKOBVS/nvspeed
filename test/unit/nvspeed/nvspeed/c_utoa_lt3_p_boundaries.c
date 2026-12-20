#define NVSPEED_TEST_MAIN c_utoa_lt3_p_boundaries
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_c_utoa_lt3_p_boundaries(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-utoa-XXXXXX";
	int fd = mkstemp(path);
	unsigned int old_len = 0;
	T_ASSERT(fd >= 0);
	/* Drive every value through nv_temp_write, the only production caller, so
	 * each inlined copy of c_utoa_lt3_p sees all three digit ranges. */
	for (unsigned int num = 0; num < 1000; ++num) {
		char expected[16];
		char out[16] = {0};
		int len = snprintf(expected, sizeof expected, "%u000\n", num);
		T_ASSERT_EQ(nv_temp_write(fd, num, &old_len), 0);
		T_ASSERT_EQ(old_len, (unsigned int)len);
		T_ASSERT_EQ(pread(fd, out, sizeof out, 0), (ssize_t)len);
		T_ASSERT_MEM(out, expected, (size_t)len);
	}
	close(fd);
	unlink(path);
	return 0;
}
