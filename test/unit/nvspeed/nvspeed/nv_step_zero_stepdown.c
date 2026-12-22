#define NVSPEED_TEST_STEPDOWN_ZERO
#define NVSPEED_TEST_MAIN nv_step_zero_stepdown
#include "nvspeed_fixture.h"

int
test_spec_nv_step_zero_stepdown(void)
{
	/* STEPDOWN_MAX == 0 means "no ramp-down limit", not "never ramp down". */
	T_ASSERT_EQ(STEPDOWN_MAX, 0);
	T_ASSERT_EQ(nv_step(30, 100), 30);
	T_ASSERT_EQ(nv_step(0, 100), 0);
	T_ASSERT_EQ(nv_step(50, 51), 50);
	/* Increases are still immediate. */
	T_ASSERT_EQ(nv_step(80, 33), 80);
	return 0;
}
