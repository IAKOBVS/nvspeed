#define NVSPEED_TEST_MAIN nv_mainloop_bfs_stale_file
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_bfs_stale_file(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int64_t value = -1;
	test_reset_all();
	/* A legacy text temp file at the counter path must be replaced. */
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, "45000\n"), 0);
	nvml_fake.device_count = 1;
	nvml_fake.temp[0] = 62;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 62);
	/* A removed counter is recreated by the next run. */
	(void)unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	nvml_fake.temp[0] = 66;
	test_run_loop(2);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 66);
	test_free_devices();
	return 0;
}
