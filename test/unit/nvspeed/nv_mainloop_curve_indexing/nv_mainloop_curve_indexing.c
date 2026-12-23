#define NVSPEED_TEST_MAIN nv_mainloop_curve_indexing
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_curve_indexing(void)
{
	unsigned int temps[6] = {0, 52, 59, 82, 46, 69};
	unsigned int expected[6] = {33, 35, 50, 100, 36, 99};
	unsigned int last = 0;
	unsigned int fans = 1;
	for (unsigned int c = 0; c < 6; ++c) {
		test_reset_all();
		if (c >= 4)
			nv_temptospeed = nv_table_temptospeed_high;
		nvml_fake.temp[0] = temps[c];
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
		T_ASSERT_EQ(nvml_fake.speed_calls[0].value, expected[c]);
		test_free_devices();
	}
	return 0;
}
