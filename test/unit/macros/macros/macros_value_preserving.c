#include "test.h"
#include "macros.h"
#include <string.h>

int
test_spec_macros_value_preserving(void)
{
	unsigned char table[4];
	T_ASSERT_EQ(LEN(table), 4);
	T_ASSERT_EQ(S_LEN("abc"), 3);
	T_ASSERT_EQ((int)likely(1), 1);
	T_ASSERT_EQ((int)unlikely(0), 0);
	T_ASSERT(HAVE_NANOSLEEP == 0 || HAVE_NANOSLEEP == 1);
	T_ASSERT(strlen(ASSERT_FUNC) > 0);
	{
		char buf[8];
		DBG(buf[0] = 'd');
#ifdef DEBUG
		T_ASSERT_EQ(buf[0], 'd');
#else
		(void)buf;
#endif
	}
	return 0;
}
