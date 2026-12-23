#define NVSPEED_TEST_MAIN nv_cleanup_side_effects
#include "nvspeed_fixture.h"

int
test_spec_nv_cleanup_side_effects(void)
{
	unsigned int fans[2] = {1, 3};
	unsigned int last[2] = {33, 50};
#if NVSPEED_TEMP_BFS
	struct stat bfs_before;
	struct stat bfs_after;
	int64_t value = -1;
#endif
	test_reset_all();
	nvml_fake_reset();
	test_setup_devices(2, last, fans);
	nv_inited = 1;
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, "55000\n");
#if NVSPEED_TEMP_BFS
	{
		bfs_writer_ty writer = {0};
		T_ASSERT_EQ(bfs_writer_open(&writer, NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS), 0);
		T_ASSERT_EQ(bfs_write(&writer, 55), 0);
		bfs_writer_close(&writer);
	}
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &bfs_before), 0);
#endif
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "medium\n");
	test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, "");
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 4);
	for (unsigned int call = 0; call < 4; ++call) {
		T_ASSERT_EQ(nvml_fake.policy_calls[call].device, call < 1 ? 0 : 1);
		T_ASSERT_EQ(nvml_fake.policy_calls[call].fan, call < 1 ? 0 : call - 1);
		T_ASSERT_EQ(nvml_fake.policy_calls[call].policy,
		            (unsigned int)NVML_FAN_POLICY_TEMPERATURE_CONTINOUS_SW);
	}
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	nv_cleanup();
	T_ASSERT_EQ(nvml_fake.shutdown_calls, 1);
	T_ASSERT_EQ(nvml_fake.set_policy_calls, 4);
	T_ASSERT_EQ(nv_device_count, 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
#if NVSPEED_TEMP_BFS
	/* The counter persists: readers keep the same inode and the seq keeps
	 * moving across a restart instead of resetting on a fresh file. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) == 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &bfs_after), 0);
	T_ASSERT_EQ(bfs_after.st_dev, bfs_before.st_dev);
	T_ASSERT_EQ(bfs_after.st_ino, bfs_before.st_ino);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 55);
#else
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
#endif
	/* The lock file and its directory persist across cleanup. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0);
	T_ASSERT(access(NVSPEED_PATH, F_OK) == 0);
	T_ASSERT(nv == NULL);
	nv_inited = 0;
	return 0;
}
