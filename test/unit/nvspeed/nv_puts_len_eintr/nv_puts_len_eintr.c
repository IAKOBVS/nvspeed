#define NVSPEED_TEST_MAIN nv_puts_len_eintr
#include "nvspeed_fixture.h"

int
test_spec_nv_puts_len_eintr(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-puts-eintr-XXXXXX";
	const char *text = "interrupted";
	unsigned int len = (unsigned int)strlen(text);
	char *out;
	int fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	close(fd);
	unlink(path);
	/* A signal-interrupted write must be retried, not reported as failure. */
	test_write_eintr = 1;
	T_ASSERT_EQ(nv_puts_len(path, O_CREAT | O_EXCL, text, len), 0);
	T_ASSERT_EQ(test_write_eintr, 0);
	out = test_read_file(path, NULL);
	T_ASSERT(out != NULL);
	T_ASSERT_MEM(out, text, len);
	free(out);
	unlink(path);
	return 0;
}
