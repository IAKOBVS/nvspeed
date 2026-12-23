#define NVSPEED_TEST_MAIN nv_step_all_paths
#include "nvspeed_fixture.h"

int
test_spec_nv_step_all_paths(void)
{
	T_ASSERT_EQ(nv_step(80, 33), 80);
	T_ASSERT_EQ(nv_step(33, 33), 33);
	T_ASSERT_EQ(nv_step(33, 80), 76);
	T_ASSERT_EQ(nv_step(33, 37), 33);
	T_ASSERT_EQ(nv_step(33, 36), 33);
	T_ASSERT_EQ(nv_step(33, 4), 33);
	T_ASSERT_EQ(nv_step(33, 0), 33);
	T_ASSERT_EQ(nv_step(10, 40), 36);
	T_ASSERT_EQ(nv_step(33, STEPDOWN_MAX), 33);
	T_ASSERT_EQ(nv_step(33, STEPDOWN_MAX + 1), 33);
	T_ASSERT_EQ(nv_step(0, 0), 0);
	T_ASSERT_EQ(nv_step(0, 10), 10 - STEPDOWN_MAX);
	T_ASSERT_EQ(nv_step(100, 0), 100);
	T_ASSERT_EQ(nv_step(1, STEPDOWN_MAX + 2), 2);
	return 0;
}
