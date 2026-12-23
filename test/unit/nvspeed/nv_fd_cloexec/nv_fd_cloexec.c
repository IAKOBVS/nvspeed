#define NVSPEED_TEST_MAIN nv_fd_cloexec
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_fd_cloexec(void)
{
	int temp_fd;

	test_reset_all();
	nv_temptospeed = FAN_CURVE_DEFAULT;
	nv_mode_setup();
	T_ASSERT(nv_fd_lock >= 0);
	T_ASSERT((fcntl(nv_fd_lock, F_GETFD) & FD_CLOEXEC) != 0);
	temp_fd = nv_temp_init();
	T_ASSERT(temp_fd >= 0);
	T_ASSERT((fcntl(temp_fd, F_GETFD) & FD_CLOEXEC) != 0);
	close(temp_fd);
	nv_mode_cleanup();
	return 0;
}
