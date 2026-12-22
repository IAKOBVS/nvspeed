/* F4: the commanded fan speed ignores the hardware min/max range.
 *
 * nv_init() queries nvmlDeviceGetMinMaxFanSpeed() but only prints the values,
 * and nv_mainloop() passes the raw curve value to nvmlDeviceSetFanSpeed_v2().
 * A curve entry above the fan's maximum asks the hardware for a speed it
 * cannot deliver.
 *
 * This repro lowers the fake fan's maximum below the curve value and checks
 * the speed that reaches nvmlDeviceSetFanSpeed_v2().
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f4_hw_fan_range
#include "nvspeed_fixture.h"

int
main(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;

	printf("F4 hardware fan range repro\n");
	test_reset_all();
	nvml_fake.min_speed = 33;
	nvml_fake.max_speed = 50;
	nvml_fake.temp[0] = 80;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	printf("curve value at %u C: %u\n", nvml_fake.temp[0],
	       (unsigned)nv_table_temptospeed_med[80]);
	printf("hardware range: %u..%u\n", nvml_fake.min_speed, nvml_fake.max_speed);
	printf("fan speed applied: %u\n", nvml_fake.speed_calls[0].value);
	printf("expected: %u (clamped to the hardware maximum)\n", nvml_fake.max_speed);
	test_free_devices();
	return nvml_fake.speed_calls[0].value == nvml_fake.max_speed ? 0 : 1;
}
