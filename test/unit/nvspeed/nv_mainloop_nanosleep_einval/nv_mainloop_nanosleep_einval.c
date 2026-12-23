#define NVSPEED_TEST_MAIN nv_mainloop_nanosleep_einval
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_nanosleep_einval(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;

	test_reset_all();
	nvml_fake.device_count = 1;
	nvml_fake.temp[0] = 60;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	/* Invalid timespec: nanosleep() would return EINVAL forever, so an
	 * ignored error spins the loop at 100% CPU. */
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 1000000000L;
	test_nanosleep_immediate = 1; /* a valid interval does not really sleep */
	test_run_loop(2);
	T_ASSERT_EQ(test_nanosleep_calls, 2);
	T_ASSERT(nv_ts.tv_sec >= 0);
	T_ASSERT(nv_ts.tv_nsec >= 0);
	T_ASSERT(nv_ts.tv_nsec < 1000000000L);
	test_free_devices();
	return 0;
}
