#define NVSPEED_TEST_MAIN c_utoa_lt3_p_boundaries
#include "nvspeed_fixture.h"

int
test_spec_c_utoa_lt3_p_boundaries(void)
{
	char buf[8];
	char *end;
	memset(buf, 'x', sizeof buf);
	end = c_utoa_lt3_p(10, buf);
	T_ASSERT_EQ(end - buf, 2);
	T_ASSERT_MEM(buf, "10", 2);
	T_ASSERT_EQ(buf[2], 'x');
	end = c_utoa_lt3_p(999, buf);
	T_ASSERT_EQ(end - buf, 3);
	T_ASSERT_MEM(buf, "999", 3);
	T_ASSERT_EQ(buf[3], 'x');
	end = c_utoa_lt3_p(0, buf);
	T_ASSERT_EQ(end - buf, 1);
	T_ASSERT_EQ(buf[0], '0');
	return 0;
}
