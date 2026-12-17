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
	unlink(path);
	return 0;
}
