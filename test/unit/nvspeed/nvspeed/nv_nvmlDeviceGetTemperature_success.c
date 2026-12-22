#define NVSPEED_TEST_MAIN nv_nvmlDeviceGetTemperature_success
#include "nvspeed_fixture.h"

int
test_spec_nv_nvmlDeviceGetTemperature_success(void)
{
	unsigned int temp = 0;
	nvmlReturn_t ret;
	test_reset_all();
	nvml_fake.temp[0] = 61;
	ret = nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, &temp);
	T_ASSERT_EQ(ret, NVML_SUCCESS);
	T_ASSERT_EQ(temp, 61);
	T_ASSERT_EQ(nvml_fake.last_sensor, (unsigned int)NVML_TEMPERATURE_GPU);
#if USE_NVML_DEVICEGETTEMPERATUREV
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 1);
	T_ASSERT_EQ(nvml_fake.last_version, (unsigned int)nvmlTemperature_v1);
	nvml_fake.temp[0] = (unsigned int)-1;
	temp = 123;
	ret = nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, &temp);
	T_ASSERT_EQ(ret, NVML_SUCCESS);
	T_ASSERT_EQ((int)nvml_fake.last_temp_value, -1);
	T_ASSERT_EQ(temp, 0);
#else
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 1);
#endif
	return 0;
}
