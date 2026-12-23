#define NVSPEED_TEST_MAIN nv_mainloop_bfs_seq_heartbeat
#include "nvspeed_fixture.h"

int
test_spec_nv_mainloop_bfs_seq_heartbeat(void)
{
	unsigned int last = 33;
	unsigned int fans = 1;
	int64_t value = -1;
	uint64_t seq1 = 0;
	uint64_t seq2 = 0;
	test_reset_all();
	nvml_fake.device_count = 1;
	nvml_fake.temp[0] = 40;
	nvml_fake.num_fans[0] = 1;
	test_setup_devices(1, &last, &fans);
	test_run_loop(1);
	T_ASSERT_EQ(test_bfs_read_seq(&value, &seq1), 0);
	T_ASSERT_EQ(value, 40);
	/* An unchanged temperature still bumps seq: the writer is alive. */
	test_run_loop(2);
	T_ASSERT_EQ(test_bfs_read_seq(&value, &seq2), 0);
	T_ASSERT_EQ(value, 40);
	/* seq is for equality comparison only (no ordering guarantee): a
	 * changed seq is what proves the writer published again. */
	T_ASSERT(seq2 != seq1);
	test_free_devices();
	return 0;
}
