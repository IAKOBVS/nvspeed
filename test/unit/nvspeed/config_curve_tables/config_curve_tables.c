#define NVSPEED_TEST_MAIN config_curve_tables
#include "nvspeed_fixture.h"

int
test_spec_config_curve_tables(void)
{
	T_ASSERT((const unsigned char *)FAN_CURVE_DEFAULT == (const unsigned char *)nv_table_temptospeed_med);
	T_ASSERT_EQ(LEN(nv_table_temptospeed_med), LEN(nv_table_temptospeed_high));
	T_ASSERT(LEN(nv_table_temptospeed_med) >= 101);
	for (unsigned int i = 0; i < LEN(nv_table_temptospeed_med); ++i) {
		T_ASSERT(nv_table_temptospeed_med[i] <= 100);
		T_ASSERT(nv_table_temptospeed_high[i] <= 100);
	}
	return 0;
}
