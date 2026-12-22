/* F7: NVSPEED_CURVE_LEN is derived from the medium table only and applied to
 * every other curve table without a compile-time length check.
 *
 * The short table below stands in for a user curve (or a high table) that is
 * shorter than the medium table: the same LEN-based macro still clamps the
 * index to the medium length, so the read runs past the short table. Built
 * with AddressSanitizer the out-of-bounds access is reported at run time; a
 * compile-time check would have rejected the mismatch instead.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#include "config.h"
#include <stdio.h>

#define LEN(X) (sizeof(X) / sizeof((X[0])))
#define NVSPEED_CURVE_LEN LEN(nv_table_temptospeed_med)

/* One entry shorter than the medium table, as a mismatched config.h could be. */
static const unsigned char nv_table_temptospeed_short[NVSPEED_CURVE_LEN - 1];

int
main(void)
{
	const unsigned char *table = nv_table_temptospeed_short;
	unsigned int temp = NVSPEED_CURVE_LEN - 1;
	unsigned int index = temp < NVSPEED_CURVE_LEN ? temp : NVSPEED_CURVE_LEN - 1;
	volatile unsigned char value;

	printf("F7 curve-length repro\n");
	printf("medium table length (NVSPEED_CURVE_LEN): %u\n", (unsigned int)NVSPEED_CURVE_LEN);
	printf("short table length: %u\n", (unsigned int)LEN(nv_table_temptospeed_short));
	printf("index used for temp %u: %u\n", temp, index);
	fflush(stdout);
	value = table[index];
	printf("read value: %u\n", value);
	return 0;
}
