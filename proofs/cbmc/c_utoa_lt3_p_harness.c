/* CBMC harness for c_utoa_lt3_p() (nvspeed.c, spec_c_utoa_lt3_p).
 *
 * Include pattern copied from the unit tests: nvspeed_fixture.h with
 * NVSPEED_TEST_TEXT_IPC selects the legacy text backend so the formatter is
 * compiled, and includes nvspeed.c with main() renamed.
 *
 * The documented domain is num <= 999; the buffer contract is "at least 3
 * writable bytes", so the harness uses a 4-byte buffer with a sentinel in
 * buf[3] to show the function never writes a fourth byte. Properties:
 *   - the return pointer is buf+1, buf+2 or buf+3 and matches the decimal
 *     digit count of num;
 *   - the written bytes are exactly the decimal digits of num (digits only,
 *     and each digit matches num's corresponding base-10 digit);
 *   - buf[3] keeps its sentinel (no write past the 3 documented bytes);
 *   - --bounds-check/--pointer-check cover the in-bounds writes.
 *
 * Run (from the nvspeed repo root):
 *   cbmc -I. -Itest/include -DENABLE_ASSERTS --unwind 4 \
 *        --bounds-check --pointer-check \
 *        proofs/cbmc/c_utoa_lt3_p_harness.c
 */
#define NVSPEED_TEST_MAIN cbmc_c_utoa_lt3_p
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"
#include <assert.h>

#include "cprover_stubs.h"

#define SENTINEL '#'

int
main(void)
{
	unsigned int num = nondet_uint();
	unsigned int d0, d1, d2;
	unsigned int len;
	char buf[4];
	char *end;

	__CPROVER_assume(num <= 999);
	buf[0] = SENTINEL;
	buf[1] = SENTINEL;
	buf[2] = SENTINEL;
	buf[3] = SENTINEL;

	end = c_utoa_lt3_p(num, buf);
	len = (unsigned int)(end - buf);
	d0 = num % 10;
	d1 = (num / 10) % 10;
	d2 = num / 100;

	/* Length is 1..3 and the return pointer is one past the last digit. */
	assert(len >= 1 && len <= 3);
	assert(end == buf + len);

	/* No write past the three documented bytes. */
	assert(buf[3] == SENTINEL);

	/* Exact digits: no sign, no padding, no terminator. */
	if (len == 1) {
		assert(num < 10);
		assert(buf[0] == '0' + (char)d0);
	} else if (len == 2) {
		assert(num >= 10 && num <= 99);
		assert(buf[0] == '0' + (char)d1);
		assert(buf[1] == '0' + (char)d0);
	} else {
		assert(num >= 100 && num <= 999);
		assert(buf[0] == '0' + (char)d2);
		assert(buf[1] == '0' + (char)d1);
		assert(buf[2] == '0' + (char)d0);
	}

	/* Digits only. */
	assert(buf[0] >= '0' && buf[0] <= '9');
	assert(len < 2 || (buf[1] >= '0' && buf[1] <= '9'));
	assert(len < 3 || (buf[2] >= '0' && buf[2] <= '9'));
	return 0;
}
