#define NVSPEED_TEST_MAIN nv_temp_init_success
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_init_success(void)
{
	int fd;
	struct stat st;
	mode_t mask;
	test_reset_all();
	fd = nv_temp_init();
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &st), 0);
	T_ASSERT_EQ(st.st_mode & 0777, 0644);
	close(fd);
	/* Without the chmod, the mode must already come from open() itself. */
	test_reset_all();
	test_chmod_skip = 1;
	mask = umask(0);
	fd = nv_temp_init();
	umask(mask);
	test_chmod_skip = 0;
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, &st), 0);
	T_ASSERT_EQ(st.st_mode & 0777, 0644);
	close(fd);
	return 0;
}
