#define NVSPEED_TEST_MAIN nv_init_low_idle_curve
#include "nvspeed_fixture.h"

int
test_spec_nv_init_low_idle_curve(void)
{
	test_reset_all();
	/* A curve that idles at 0 is valid: the hardware minimum (33) is the
	 * lowest speed that can be commanded. */
	nv_temptospeed = test_low_curve;
	T_ASSERT_EQ(nv_init(), 0);
	T_ASSERT_EQ(nv_device_count, 1);
	T_ASSERT_EQ(nv[0].num_fans, 1);
	free(nv);
	nv = NULL;
	nv_inited = 0;
	return 0;
}
