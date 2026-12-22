/* F17: the long-lived temp and lock descriptors lack O_CLOEXEC.
 *
 * nv_temp_init() and nv_mode_setup() keep their descriptors open for the
 * process lifetime (or until cleanup). Without O_CLOEXEC a child forked or
 * exec'd by the daemon inherits them, holding the single-instance lock and
 * the IPC file open.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f17_cloexec
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
main(void)
{
	int temp_fd;

	test_reset_all();
	nv_temptospeed = FAN_CURVE_DEFAULT;
	nv_mode_setup();
	printf("F17 O_CLOEXEC repro\n");
	printf("lock fd FD_CLOEXEC: %d\n",
	       nv_fd_lock >= 0 && (fcntl(nv_fd_lock, F_GETFD) & FD_CLOEXEC) != 0);
	temp_fd = nv_temp_init();
	printf("temp fd FD_CLOEXEC: %d\n",
	       temp_fd >= 0 && (fcntl(temp_fd, F_GETFD) & FD_CLOEXEC) != 0);
	if (temp_fd >= 0)
		close(temp_fd);
	nv_mode_cleanup();
	printf("expected after fix: both 1\n");
	return 0;
}
