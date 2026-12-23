#define NVSPEED_TEST_MAIN nv_mainloop_immediate_quit
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_immediate_quit(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	test_reset_all();
	test_setup_devices(1, &last, &fans);
	nv_quit = 1;
	nv_mainloop();
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 0);
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 0);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	/* The loop never ran, so no temperature was published. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
	test_free_devices();
	return 0;
}
