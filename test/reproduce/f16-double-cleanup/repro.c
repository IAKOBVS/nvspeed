/* F16: nv_cleanup() is not idempotent - nv_inited is never cleared, so a
 * second call runs nvmlShutdown() (and the fan-policy restore) again.
 *
 * The fake NVML counts shutdown/policy calls, so the double call is directly
 * observable. Standalone reproduction; not part of the default suite.
 * Build/run instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f16_double_cleanup
#include "nvspeed_fixture.h"

int
main(void)
{
	unsigned int last[1] = {50};
	unsigned int fans[1] = {2};

	test_reset_all();
	test_setup_devices(1, last, fans);
	nv_inited = 1;

	printf("F16 double cleanup repro\n");
	nv_cleanup();
	printf("after 1st nv_cleanup: nvmlShutdown=%u, fan-policy restores=%u, nv=%s\n",
	       nvml_fake.shutdown_calls, nvml_fake.set_policy_calls,
	       nv == NULL ? "NULL" : "non-NULL");
	nv_cleanup();
	printf("after 2nd nv_cleanup: nvmlShutdown=%u, fan-policy restores=%u, nv=%s\n",
	       nvml_fake.shutdown_calls, nvml_fake.set_policy_calls,
	       nv == NULL ? "NULL" : "non-NULL");

	nv_inited = 0;
	test_cleanup_paths();
	return 0;
}
