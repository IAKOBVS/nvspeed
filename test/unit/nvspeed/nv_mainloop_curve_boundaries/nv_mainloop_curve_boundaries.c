#define NVSPEED_TEST_MAIN nv_mainloop_curve_boundaries
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_curve_boundaries(void)
{
	unsigned char curve[256];
	unsigned int temps[7] = {9, 10, 99, 100, 119, 120, 255};
	/* Entries past the last curve index are clamped to the hottest entry. */
	unsigned int expected[7] = {9, 10, 99, 100, 119, 119, 119};
	unsigned int last = 0;
	unsigned int fans = 1;
	for (unsigned int i = 0; i < sizeof curve; ++i)
		curve[i] = (unsigned char)i;
	for (unsigned int c = 0; c < 7; ++c) {
		test_reset_all();
		nv_temptospeed = curve;
		/* This test covers curve indexing, not the hardware range. */
		nvml_fake.min_speed = 0;
		nvml_fake.max_speed = 255;
		nvml_fake.temp[0] = temps[c];
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
		T_ASSERT_EQ(nvml_fake.set_speed_calls, 1);
		T_ASSERT_EQ(nvml_fake.speed_calls[0].value, expected[c]);
		T_ASSERT_EQ(nv[0].speed_last, expected[c]);
		test_free_devices();
	}
	return 0;
}
