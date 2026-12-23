#define NVSPEED_TEST_MAIN nv_mainloop_zero_temp_first_write
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_zero_temp_first_write(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int64_t value = -1;
	test_reset_all();
	nvml_fake.temp[0] = 0;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	/* Zero degrees on the first sample must still be published. */
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 0);
	test_free_devices();
	return 0;
}
