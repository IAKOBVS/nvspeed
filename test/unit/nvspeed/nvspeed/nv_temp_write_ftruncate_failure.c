#define NVSPEED_TEST_MAIN nv_temp_write_ftruncate_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_write_ftruncate_failure(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-ftrunc-XXXXXX";
	unsigned int old_len = 0;
	char out[16] = {0};
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	test_ftruncate_fail = 1;
	T_ASSERT_EQ(nv_temp_write(fd, 100, &old_len), 0);
	test_ftruncate_fail = 0;
	T_ASSERT_EQ(old_len, 7);
	T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 7);
	T_ASSERT_MEM(out, "100000\n", 7);
	close(fd);
	unlink(path);
	return 0;
}
