#define NVSPEED_TEST_MAIN nv_mainloop_bfs_stale_file
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_bfs_stale_file(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int64_t value = -1;
	uint64_t seq_before = 0;
	uint64_t seq_after = 0;
	struct stat before;
	struct stat after;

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
	/* The counter is reused by the next run: same inode, the value is updated
	 * in place, and seq keeps advancing instead of restarting from a fresh
	 * file (readers pinned to the old inode would otherwise never see it). */
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &before), 0);
	T_ASSERT_EQ(test_bfs_read_seq(&value, &seq_before), 0);
	nvml_fake.temp[0] = 66;
	test_run_loop(2);
	T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS, &after), 0);
	T_ASSERT_EQ(after.st_dev, before.st_dev);
	T_ASSERT_EQ(after.st_ino, before.st_ino);
	T_ASSERT_EQ(test_bfs_read_seq(&value, &seq_after), 0);
	T_ASSERT_EQ(value, 66);
	/* seq is for equality comparison only: a changed seq proves the same
	 * writer kept publishing into the reused inode. */
	T_ASSERT(seq_after != seq_before);
	/* External removal is still recovered: the writer recreates the file. */
	T_ASSERT_EQ(unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS), 0);
	nvml_fake.temp[0] = 67;
	test_run_loop(3);
	T_ASSERT_EQ(test_bfs_read(&value), 0);
	T_ASSERT_EQ(value, 67);
	test_free_devices();
	return 0;
}
