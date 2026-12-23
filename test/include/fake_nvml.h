#ifndef NVSPEED_TEST_FAKE_NVML_H
#define NVSPEED_TEST_FAKE_NVML_H 1

#include <stdint.h>
#include <string.h>

#define NVML_FAKE_MAX_DEVICES 4
#define NVML_FAKE_MAX_FANS 4
#define NVML_FAKE_MAX_CALLS 32
#define nvmlTemperature_v1 1

#if defined(__GNUC__) || defined(__clang__)
#	define NVML_FAKE_UNUSED __attribute__((unused))
#else
#	define NVML_FAKE_UNUSED
#endif

typedef enum {
	NVML_SUCCESS = 0,
	NVML_ERROR_INVALID_ARGUMENT = 1,
	NVML_ERROR_NOT_SUPPORTED = 3,
	NVML_ERROR_UNKNOWN = 999
} nvmlReturn_t;

typedef void *nvmlDevice_t;

typedef enum {
	NVML_TEMPERATURE_GPU = 0
} nvmlTemperatureSensors_t;

typedef enum {
	NVML_FAN_POLICY_TEMPERATURE_CONTINOUS_SW = 0
} nvmlFanControlPolicy_t;

typedef struct {
	unsigned int version;
	nvmlTemperatureSensors_t sensorType;
	int temperature;
} nvmlTemperature_t;

struct nvml_fake_call {
	unsigned int device;
	unsigned int fan;
	unsigned int value;
	nvmlFanControlPolicy_t policy;
};

struct nvml_fake_state {
	unsigned int device_count;
	unsigned int temp[NVML_FAKE_MAX_DEVICES];
	unsigned int num_fans[NVML_FAKE_MAX_DEVICES];
	unsigned int fan_last[NVML_FAKE_MAX_DEVICES];
	int fail_init;
	int fail_count;
	int fail_handle;
	int fail_minmax;
	int fail_fanspeed;
	int fail_numfans;
	unsigned int unsupported_mask;
	unsigned int unsupported_fanspeed_mask;
	unsigned int unsupported_numfans_mask;
	int fail_temp;
	int fail_temp_v;
	int fail_set_speed;
	int fail_set_policy;
	int null_handle;
	unsigned int min_speed;
	unsigned int max_speed;
	unsigned int fail_handle_after;
	unsigned int fail_temp_after;
	unsigned int fail_temp_v_after;
	unsigned int fail_set_speed_after;
	unsigned int init_calls;
	unsigned int shutdown_calls;
	unsigned int count_calls;
	unsigned int handle_calls;
	unsigned int minmax_calls;
	unsigned int fanspeed_calls;
	unsigned int numfans_calls;
	unsigned int get_temp_calls;
	unsigned int get_temp_v_calls;
	unsigned int set_speed_calls;
	unsigned int set_policy_calls;
	unsigned int last_sensor;
	unsigned int last_version;
	unsigned int last_temp_device;
	unsigned int last_temp_value;
	struct nvml_fake_call speed_calls[NVML_FAKE_MAX_CALLS];
	struct nvml_fake_call policy_calls[NVML_FAKE_MAX_CALLS];
	void (*temp_hook)(void);
};

static struct nvml_fake_state nvml_fake;

static NVML_FAKE_UNUSED nvmlDevice_t
nvml_fake_handle(unsigned int index)
{
	return (nvmlDevice_t)(uintptr_t)(index + 1);
}

static NVML_FAKE_UNUSED unsigned int
nvml_fake_index(nvmlDevice_t device)
{
	unsigned int index = (unsigned int)(uintptr_t)device;
	return index ? index - 1 : 0;
}

static NVML_FAKE_UNUSED void
nvml_fake_reset(void)
{
	memset(&nvml_fake, 0, sizeof nvml_fake);
	nvml_fake.device_count = 1;
	nvml_fake.num_fans[0] = 1;
	nvml_fake.fan_last[0] = 33;
	nvml_fake.min_speed = 33;
	nvml_fake.max_speed = 100;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlInit(void)
{
	++nvml_fake.init_calls;
	return nvml_fake.fail_init ? NVML_ERROR_UNKNOWN : NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlShutdown(void)
{
	++nvml_fake.shutdown_calls;
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetCount(unsigned int *count)
{
	++nvml_fake.count_calls;
	if (nvml_fake.fail_count)
		return NVML_ERROR_UNKNOWN;
	*count = nvml_fake.device_count;
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetHandleByIndex(unsigned int index, nvmlDevice_t *device)
{
	++nvml_fake.handle_calls;
	if (nvml_fake.fail_handle ||
	    (nvml_fake.fail_handle_after && nvml_fake.handle_calls > nvml_fake.fail_handle_after) ||
	    index >= NVML_FAKE_MAX_DEVICES)
		return NVML_ERROR_UNKNOWN;
	*device = nvml_fake.null_handle ? NULL : nvml_fake_handle(index);
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED int
nvml_fake_mask_unsupported(unsigned int mask, nvmlDevice_t device)
{
	return (int)((mask >> nvml_fake_index(device)) & 1u);
}

static NVML_FAKE_UNUSED int
nvml_fake_unsupported(nvmlDevice_t device)
{
	return nvml_fake_mask_unsupported(nvml_fake.unsupported_mask, device);
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetMinMaxFanSpeed(nvmlDevice_t device, unsigned int *min, unsigned int *max)
{
	++nvml_fake.minmax_calls;
	if (nvml_fake_unsupported(device))
		return NVML_ERROR_NOT_SUPPORTED;
	if (nvml_fake.fail_minmax)
		return NVML_ERROR_UNKNOWN;
	*min = nvml_fake.min_speed;
	*max = nvml_fake.max_speed;
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetFanSpeed(nvmlDevice_t device, unsigned int *speed)
{
	++nvml_fake.fanspeed_calls;
	if (nvml_fake_unsupported(device) ||
	    nvml_fake_mask_unsupported(nvml_fake.unsupported_fanspeed_mask, device))
		return NVML_ERROR_NOT_SUPPORTED;
	if (nvml_fake.fail_fanspeed)
		return NVML_ERROR_UNKNOWN;
	*speed = nvml_fake.fan_last[nvml_fake_index(device)];
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetNumFans(nvmlDevice_t device, unsigned int *num)
{
	++nvml_fake.numfans_calls;
	if (nvml_fake_unsupported(device) ||
	    nvml_fake_mask_unsupported(nvml_fake.unsupported_numfans_mask, device))
		return NVML_ERROR_NOT_SUPPORTED;
	if (nvml_fake.fail_numfans)
		return NVML_ERROR_UNKNOWN;
	*num = nvml_fake.num_fans[nvml_fake_index(device)];
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetTemperature(nvmlDevice_t device, nvmlTemperatureSensors_t sensor, unsigned int *temp)
{
	++nvml_fake.get_temp_calls;
	nvml_fake.last_temp_device = nvml_fake_index(device);
	nvml_fake.last_sensor = (unsigned int)sensor;
	nvml_fake.last_temp_value = nvml_fake.temp[nvml_fake_index(device)];
	*temp = nvml_fake.last_temp_value;
	if (nvml_fake.temp_hook)
		nvml_fake.temp_hook();
	return (nvml_fake.fail_temp ||
	        (nvml_fake.fail_temp_after && nvml_fake.get_temp_calls > nvml_fake.fail_temp_after))
	           ? NVML_ERROR_UNKNOWN
	           : NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceGetTemperatureV(nvmlDevice_t device, nvmlTemperature_t *temp)
{
	++nvml_fake.get_temp_v_calls;
	nvml_fake.last_temp_device = nvml_fake_index(device);
	nvml_fake.last_sensor = (unsigned int)temp->sensorType;
	nvml_fake.last_version = (unsigned int)temp->version;
	nvml_fake.last_temp_value = nvml_fake.temp[nvml_fake_index(device)];
	temp->temperature = (int)nvml_fake.last_temp_value;
	if (nvml_fake.temp_hook)
		nvml_fake.temp_hook();
	return (nvml_fake.fail_temp_v ||
	        (nvml_fake.fail_temp_v_after && nvml_fake.get_temp_v_calls > nvml_fake.fail_temp_v_after))
	           ? NVML_ERROR_UNKNOWN
	           : NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceSetFanSpeed_v2(nvmlDevice_t device, unsigned int fan, unsigned int speed)
{
	if (nvml_fake.fail_set_speed ||
	    (nvml_fake.fail_set_speed_after && nvml_fake.set_speed_calls >= nvml_fake.fail_set_speed_after))
		return NVML_ERROR_UNKNOWN;
	if (nvml_fake.set_speed_calls < NVML_FAKE_MAX_CALLS) {
		struct nvml_fake_call *call = &nvml_fake.speed_calls[nvml_fake.set_speed_calls];
		call->device = nvml_fake_index(device);
		call->fan = fan;
		call->value = speed;
	}
	++nvml_fake.set_speed_calls;
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED nvmlReturn_t
nvmlDeviceSetFanControlPolicy(nvmlDevice_t device, unsigned int fan, nvmlFanControlPolicy_t policy)
{
	if (nvml_fake.fail_set_policy)
		return NVML_ERROR_UNKNOWN;
	if (nvml_fake.set_policy_calls < NVML_FAKE_MAX_CALLS) {
		struct nvml_fake_call *call = &nvml_fake.policy_calls[nvml_fake.set_policy_calls];
		call->device = nvml_fake_index(device);
		call->fan = fan;
		call->policy = policy;
	}
	++nvml_fake.set_policy_calls;
	return NVML_SUCCESS;
}

static NVML_FAKE_UNUSED const char *
nvmlErrorString(nvmlReturn_t result)
{
	if (result == NVML_SUCCESS)
		return "Success";
	return "fake nvml error";
}

#endif /* NVSPEED_TEST_FAKE_NVML_H */
