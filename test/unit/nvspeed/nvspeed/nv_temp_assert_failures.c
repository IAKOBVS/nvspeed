#define NVSPEED_TEST_MAIN nv_temp_assert_failures
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

#define ABORT_CASE(label, ...)                                \
	do {                                                  \
		pid_t abort_pid;                              \
		test_reset_all();                             \
		abort_pid = fork();                           \
		T_ASSERT(abort_pid >= 0);                     \
		if (abort_pid == 0) {                          \
			if (test_child_stderr(TEST_ERR) != 0)  \
				_exit(77);                    \
			signal(SIGABRT, test_abort_dump);      \
			__VA_ARGS__;                          \
			_exit(0);                             \
		}                                             \
		if (test_expect_child_abort(label, abort_pid) != 0) \
			return 1;                             \
	} while (0)

/* c_utoa_lt3_p is always inlined, so every call site is a separate copy of
 * its asserts. Keep one shared call site and drive it with both aborting and
 * valid values so that copy sees every reachable branch. */
static void
utoa_probe(unsigned int num, char *buf)
{
	(void)c_utoa_lt3_p(num, buf);
}

int
test_spec_nv_temp_assert_failures(void)
{
	char buf[4];
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-temp-XXXXXX";
	unsigned int old_len = 0;
	int fd;

	ABORT_CASE("c_utoa_lt3_p null buffer",
	           utoa_probe(1, NULL));

	ABORT_CASE("c_utoa_lt3_p above 999",
	           utoa_probe(1000, buf));

	/* Valid values on the same call site cover the 538/544 branches. */
	utoa_probe(5, buf);
	utoa_probe(50, buf);
	utoa_probe(500, buf);

	ABORT_CASE("nv_temp_write negative fd",
	           (void)nv_temp_write(-1, 55, &old_len));

	ABORT_CASE("nv_temp_write null old length",
	           (void)nv_temp_write(STDOUT_FILENO, 55, NULL));

	ABORT_CASE("nv_temp_write above 999",
	           (void)nv_temp_write(STDOUT_FILENO, 1000, &old_len));

	/* Successful writes execute nv_temp_write's own inlined copy. */
	fd = mkstemp(path);
	T_ASSERT(fd >= 0);
	T_ASSERT_EQ(nv_temp_write(fd, 5, &old_len), 0);
	T_ASSERT_EQ(nv_temp_write(fd, 50, &old_len), 0);
	T_ASSERT_EQ(nv_temp_write(fd, 500, &old_len), 0);
	close(fd);
	unlink(path);
	return 0;
}
