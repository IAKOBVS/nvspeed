#define NVSPEED_TEST_MAIN nv_mainloop_temp_fd_reopen
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_temp_fd_reopen(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int after_first;
	test_reset_all();
	nvml_fake.temp[0] = 40;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT(global_fd_temp >= 0);
	after_first = test_open_fd_count();
	T_ASSERT(after_first >= 0);
	nvml_fake.temp[0] = 41;
	nv_quit = 0;
	test_temp_reads = 0;
	test_stop_at = 1;
	nvml_fake.temp_hook = test_stop_after_reads;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;
	/* The second call must close the previous temp fd before reopening it. */
	T_ASSERT(global_fd_temp >= 0);
	T_ASSERT_EQ(test_open_fd_count(), after_first);
	test_free_devices();
	return 0;
}
