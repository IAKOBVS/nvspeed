#define NVSPEED_TEST_MAIN nv_cleanup_policy_restore_failure
#include "nvspeed_fixture.h"

static int
test_count_occurrences(const char *text, const char *needle)
{
	int count = 0;
	const char *p = text;
	while ((p = strstr(p, needle)) != NULL) {
		++count;
		p += strlen(needle);
	}
	return count;
}

int
test_spec_nv_cleanup_policy_restore_failure(void)
{
	unsigned int fans[2] = {1, 2};
	unsigned int last[2] = {33, 50};
	char *err;
	int saved;
	test_reset_all();
	test_setup_devices(2, last, fans);
	nv_inited = 1;
	nvml_fake.fail_set_policy = 1;
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, ""), 0);
	fflush(stderr);
	saved = dup(STDERR_FILENO);
	T_ASSERT(saved >= 0);
	{
		int fd = open(TEST_ERR, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		T_ASSERT(fd >= 0);
		T_ASSERT(dup2(fd, STDERR_FILENO) >= 0);
		close(fd);
	}
	nv_cleanup();
	fflush(stderr);
	T_ASSERT(dup2(saved, STDERR_FILENO) >= 0);
	close(saved);
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) != 0);
	err = test_read_file(TEST_ERR, NULL);
	T_ASSERT(err != NULL);
	T_ASSERT_EQ(test_count_occurrences(err, "failed to restore fan policy"), 3);
	T_ASSERT(strstr(err, "GPU0 fan0") != NULL);
	T_ASSERT(strstr(err, "GPU1 fan1") != NULL);
	free(err);
	T_ASSERT(nv == NULL);
	nv_inited = 0;
	return 0;
}
