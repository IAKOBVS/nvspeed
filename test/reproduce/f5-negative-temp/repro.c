/* F5: a negative NVML temperature is cast to unsigned and treated as UINT_MAX.
 *
 * The fake NVML reports -1 C (stored in the unsigned temperature field, exactly
 * what a real driver writing -1 into `unsigned int *temp` produces). The
 * mainloop then clamps to the hottest curve entry, commands 100% fan speed and
 * publishes 4294967295 through binaryfs.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f5_negative_temp
#include "nvspeed_fixture.h"

int
main(void)
{
	unsigned int last[1] = {33};
	unsigned int fans[1] = {1};
	int64_t published = -1;

	test_reset_all();
	test_setup_devices(1, last, fans);
	/* NVML hands back -1 degrees C. */
	nvml_fake.temp[0] = (unsigned int)-1;
	nvml_fake.temp_hook = test_stop_after_reads;
	test_stop_at = 1;
	nv_quit = 0;
	nv_mainloop();
	nvml_fake.temp_hook = NULL;

	printf("F5 negative temperature repro\n");
	printf("NVML temperature reported (as int): %d\n", (int)nvml_fake.last_temp_value);
	printf("curve length: %u\n", (unsigned int)NVSPEED_CURVE_LEN);
	printf("curve value at the hottest entry [%u]: %u\n",
	       (unsigned int)NVSPEED_CURVE_LEN - 1,
	       (unsigned int)nv_temptospeed[NVSPEED_CURVE_LEN - 1]);
	printf("fan speed commands issued: %u\n", nvml_fake.set_speed_calls);
	if (nvml_fake.set_speed_calls > 0)
		printf("fan speed applied: %u\n", nvml_fake.speed_calls[0].value);
#if NVSPEED_TEMP_BFS
	if (test_bfs_read(&published) == 0)
		printf("published temp.bfs value: %lld\n", (long long)published);
	else
		printf("published temp.bfs value: <read failed>\n");
#endif
	test_free_devices();
	test_cleanup_paths();
	return 0;
}
