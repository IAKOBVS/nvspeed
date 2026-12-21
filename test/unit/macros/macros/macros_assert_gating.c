#include "test.h"
#include "macros.h"

#if !defined(ENABLE_ASSERTS)
#	error "test builds must define ENABLE_ASSERTS"
#endif
#if defined(NDEBUG)
#	error "test builds must not define NDEBUG"
#endif

int
test_spec_macros_assert_gating(void)
{
	volatile int evaluations = 0;

	NVSPEED_ASSERT(++evaluations == 1);
	T_ASSERT_EQ(evaluations, 1);

	NVSPEED_ASSERT((evaluations += 10) == 11);
	T_ASSERT_EQ(evaluations, 11);
	return 0;
}
