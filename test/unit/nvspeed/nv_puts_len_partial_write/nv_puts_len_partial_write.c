#define NVSPEED_TEST_MAIN nv_puts_len_partial_write
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_partial_write(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts3-XXXXXX";
	const char *text = "partial";
	unsigned int len = (unsigned int)strlen(text);
	char *out;
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	/* Short writes must be retried until every byte is written. */
	test_write_max = 2;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, text, len), 0);
	test_write_max = 0;
	T_ASSERT_EQ(test_write_calls, 4);
	out = test_read_file(path, NULL);
	T_ASSERT(out != NULL);
	T_ASSERT_MEM(out, text, len);
	free(out);
	unlink(path);
	return 0;
}
