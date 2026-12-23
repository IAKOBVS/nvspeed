#define NVSPEED_TEST_MAIN nv_nvmlDeviceGetTemperature_failure
#include "nvspeed_fixture.h"

int
test_spec_nv_nvmlDeviceGetTemperature_failure(void)
{
	unsigned int temp = 0;
	nvmlReturn_t ret;
	test_reset_all();
	nvml_fake.temp[0] = 62;
	nvml_fake.fail_temp = 1;
	nvml_fake.fail_temp_v = 1;
	ret = nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, &temp);
	T_ASSERT_EQ(ret, NVML_ERROR_UNKNOWN);
	T_ASSERT_EQ(temp, 62);
	return 0;
}
