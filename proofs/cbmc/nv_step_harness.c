/* CBMC harness for nv_step() (nvspeed.c, spec_nv_step).
 *
 * Include pattern copied from the unit tests: nvspeed_fixture.h pulls in
 * config.h, the fake NVML header and nvspeed.c with main() renamed, so the
 * static helper is callable and the real STEPDOWN_MAX from config.h is used.
 *
 * Properties, each with its own nondeterministic inputs:
 *   full_range        no assumption at all: the saturating ramp-down cannot
 *                     underflow and every documented postcondition holds;
 *   byte_range        0..255 (a fan-speed byte): the result stays <= 255;
 *   documented_range  0..100 percent (spec_nv_step @pre): postconditions
 *                     hold and the result stays <= 100;
 *   monotone          nondecreasing in both arguments;
 *   fixed_point       a converged speed is idempotent.
 *
 * Run (from the nvspeed repo root):
 *   cbmc -I. -Ilib/binaryfs -Itest/include -DENABLE_ASSERTS --unwind 4 \
 *        --bounds-check --pointer-check \
 *        proofs/cbmc/nv_step_harness.c
 */
#define NVSPEED_TEST_MAIN cbmc_nv_step
#include "nvspeed_fixture.h"
#include <assert.h>

#include "cprover_stubs.h"

static unsigned int
step_floor(unsigned int last)
{
	return last > STEPDOWN_MAX ? last - STEPDOWN_MAX : 0;
}

static void
check_postconditions(unsigned int speed, unsigned int last)
{
	unsigned int low = step_floor(last);
	unsigned int next = nv_step(speed, last);

	assert(low <= last);
	assert(next >= speed);
	assert(next >= low);
	assert(next == speed || next == low);
	assert(next <= (speed > last ? speed : last));
}

static void
check_full_range(void)
{
	unsigned int speed = nondet_uint();
	unsigned int last = nondet_uint();
	unsigned int next;

	check_postconditions(speed, last);
	next = nv_step(speed, last);
	assert(nv_step(next, next) == next);
}

static void
check_byte_range(void)
{
	unsigned int speed = nondet_uint();
	unsigned int last = nondet_uint();

	__CPROVER_assume(speed <= 255);
	__CPROVER_assume(last <= 255);
	assert(nv_step(speed, last) <= 255);
}

static void
check_documented_range(void)
{
	unsigned int speed = nondet_uint();
	unsigned int last = nondet_uint();

	__CPROVER_assume(speed <= 100);
	__CPROVER_assume(last <= 100);
	check_postconditions(speed, last);
	assert(nv_step(speed, last) <= 100);
}

static void
check_monotone(void)
{
	unsigned int speed1 = nondet_uint();
	unsigned int speed2 = nondet_uint();
	unsigned int last1 = nondet_uint();
	unsigned int last2 = nondet_uint();

	__CPROVER_assume(speed1 <= speed2);
	__CPROVER_assume(last1 <= last2);
	assert(nv_step(speed1, last1) <= nv_step(speed2, last2));
}

int
main(void)
{
	check_full_range();
	check_byte_range();
	check_documented_range();
	check_monotone();
	return 0;
}
