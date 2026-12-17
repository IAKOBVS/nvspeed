#define NVSPEED_TEST_MAIN nv_temp_write_partial_pwrite
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_write_partial_pwrite(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-pwrite-XXXXXX";
	unsigned int old_len = 0;
	char out[16] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	/* Short writes must be retried at the right offset. */
	test_pwrite_max = 3;
	T_ASSERT_EQ(nv_temp_write(fd, 123, &old_len), 0);
	test_pwrite_max = 0;
	T_ASSERT_EQ(old_len, 7);
	T_ASSERT_EQ(test_pwrite_calls, 3);
	T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 7);
	T_ASSERT_MEM(out, "123000\n", 7);
	close(fd);
	unlink(path);
	return 0;
}
