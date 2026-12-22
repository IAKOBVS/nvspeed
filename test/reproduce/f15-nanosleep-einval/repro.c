/* F15: the return value of nanosleep() is ignored.
 *
 * An invalid INTERVAL (here tv_nsec >= 1e9) makes nanosleep() fail with
 * EINVAL. Ignoring that turns the control loop into a busy loop at 100% CPU.
 * The fixture's nanosleep shim fails with EINVAL for invalid timespecs, as
 * the real syscall does.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f15_nanosleep_einval
#include "nvspeed_fixture.h"

int
main(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;

	test_reset_all();
	nvml_fake.device_count = 1;
	nvml_fake.temp[0] = 60;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	nv_ts.tv_sec = 0;
	nv_ts.tv_nsec = 1000000000L; /* invalid */
	test_nanosleep_immediate = 1; /* a valid interval does not really sleep */
	printf("F15 nanosleep-EINVAL repro\n");
	printf("interval before: %ld.%09ld\n", (long)nv_ts.tv_sec, nv_ts.tv_nsec);
	test_run_loop(2);
	printf("nanosleep calls: %u\n", test_nanosleep_calls);
	printf("last requested: %ld.%09ld\n",
	       (long)test_nanosleep_last.tv_sec, test_nanosleep_last.tv_nsec);
	printf("interval after: %ld.%09ld\n", (long)nv_ts.tv_sec, nv_ts.tv_nsec);
	printf("expected after fix: 0 <= nsec < 1000000000\n");
	test_free_devices();
	return 0;
}
