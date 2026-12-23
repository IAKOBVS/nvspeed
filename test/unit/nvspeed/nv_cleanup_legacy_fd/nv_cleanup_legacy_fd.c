#define NVSPEED_TEST_MAIN nv_cleanup_legacy_fd
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_cleanup_legacy_fd(void)
{
	int fd;
	test_reset_all();
	nvml_fake_reset();
	nv_inited = 1;
	global_fd_temp = nv_temp_init();
	T_ASSERT(global_fd_temp >= 0);
	fd = global_fd_temp;
	nv_cleanup();
	/* Cleanup closes the legacy text-backend fd and resets its global. */
	T_ASSERT_EQ(global_fd_temp, -1);
	T_ASSERT_EQ(fcntl(fd, F_GETFD), -1);
	T_ASSERT_EQ(errno, EBADF);
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	/* A second cleanup is a no-op: NVML is shut down exactly once. */
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	return 0;
}
