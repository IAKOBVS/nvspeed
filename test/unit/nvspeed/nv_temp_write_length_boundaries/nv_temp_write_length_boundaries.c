#define NVSPEED_TEST_MAIN nv_temp_write_length_boundaries
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_temp_write_length_boundaries(void)
{
	const unsigned int values[5] = {0, 9, 10, 99, 100};
	const char *expected[5] = {"0000\n", "9000\n", "10000\n", "99000\n", "100000\n"};
	const unsigned int lengths[5] = {5, 5, 6, 6, 7};
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-write-XXXXXX";
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	for (unsigned int c = 0; c < 5; ++c) {
		unsigned int old_len = 0;
		char out[16] = {0};
		T_ASSERT_EQ(nv_temp_write(fd, values[c], &old_len), 0);
		T_ASSERT_EQ(old_len, lengths[c]);
		T_ASSERT_EQ(pread(fd, out, sizeof out, 0), (ssize_t)lengths[c]);
		T_ASSERT_MEM(out, expected[c], lengths[c]);
	}
	{
		unsigned int old_len = 0;
		char out[16] = {0};
		test_ftruncate_calls = 0;
		T_ASSERT_EQ(nv_temp_write(fd, 55, &old_len), 0);
		T_ASSERT_EQ(test_ftruncate_calls, 1);
		T_ASSERT_EQ(nv_temp_write(fd, 66, &old_len), 0);
		T_ASSERT_EQ(test_ftruncate_calls, 1);
		T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 6);
		T_ASSERT_MEM(out, "66000\n", 6);
	}
	{
		unsigned int old_len = 7;
		char out[16] = {0};
		struct stat st;
		test_ftruncate_calls = 0;
		T_ASSERT_EQ(nv_temp_write(fd, 9, &old_len), 0);
		T_ASSERT_EQ(test_ftruncate_calls, 1);
		T_ASSERT_EQ(stat(path, &st), 0);
		T_ASSERT_EQ(st.st_size, 5);
		T_ASSERT_EQ(pread(fd, out, sizeof out, 0), 5);
		T_ASSERT_MEM(out, "9000\n", 5);
	}
	close(fd);
	unlink(path);
	return 0;
}
