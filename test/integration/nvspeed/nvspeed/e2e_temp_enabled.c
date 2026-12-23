#define NVSPEED_TEST_MAIN e2e_temp_enabled
#include "nvspeed_fixture.h"

int
test_spec_e2e_temp_enabled(void)
{
	unsigned int last[2] = {33, 33};
	unsigned int fans[2] = {1, 1};
	int64_t value = -1;
#if NVSPEED_TEMP_BFS
	struct stat bfs_before;
	struct stat bfs_after;
#endif
	test_reset_all();
	nvml_fake.device_count = 2;
	nvml_fake.temp[0] = 55;
	nvml_fake.temp[1] = 75;
	nvml_fake.num_fans[1] = 1;
	test_setup_devices(2, last, fans);
	test_run_loop(2);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 75);
#if NVSPEED_TEMP_BFS
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &bfs_before), 0);
#endif
	/* The legacy text backend is off by default. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 2);
	nv_cleanup();
	nv = NULL;
	nv_inited = 0;
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP, F_OK) != 0);
#if NVSPEED_TEMP_BFS
	/* Cleanup keeps the counter (and thus the directory): the next run reuses
	 * the same inode instead of restarting seq in a fresh file. */
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) == 0);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &bfs_after), 0);
	T_ASSERT_EQ(bfs_after.st_dev, bfs_before.st_dev);
	T_ASSERT_EQ(bfs_after.st_ino, bfs_before.st_ino);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 75);
	T_ASSERT(access(NVSPEED_PATH, F_OK) == 0);
#else
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, F_OK) != 0);
	T_ASSERT(access(NVSPEED_PATH, F_OK) != 0);
#endif
	T_ASSERT(access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) != 0);
	return 0;
}
