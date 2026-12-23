#define NVSPEED_TEST_MAIN nv_puts_len_excl_collision
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_excl_collision(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts1-XXXXXX";
	int fd = mkstemp(path);
	char out[8] = {0};
	T_ASSERT(fd >= 0);
	close(fd);
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, "new", 3), -1);
	fd = open(path, O_RDONLY);
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(read(fd, out, sizeof out), 0);
	close(fd);
	unlink(path);
	return 0;
}
