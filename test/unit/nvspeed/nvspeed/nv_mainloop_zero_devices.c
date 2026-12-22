#define NVSPEED_TEST_MAIN nv_mainloop_zero_devices
#include "nvspeed_fixture.h"

#include <sys/time.h>

int
test_spec_nv_mainloop_zero_devices(void)
{
	int64_t value = -1;
	uint64_t seq = 0;
	struct sigaction saved_alrm;
	struct sigaction alrm = {0};
	struct itimerval saved_timer;
	struct itimerval timer = {0};
	test_reset_all();
	/* Zero devices: the device loop never runs, but one iteration must
	 * still publish 0 degrees C and bump seq once. nv_ts is made long and
	 * SIGALRM (repeating) sets nv_quit during the first sleep, so exactly
	 * one iteration executes. */
	nv = NULL;
	nv_device_count = 0;
	nv_ts.tv_sec = 1;
	nv_ts.tv_nsec = 0;
	alrm.sa_handler = nv_sig_handler;
	sigemptyset(&alrm.sa_mask);
	T_ASSERT_EQ(sigaction(SIGALRM, &alrm, &saved_alrm), 0);
	timer.it_value.tv_usec = 20000;
	timer.it_interval.tv_usec = 20000;
	T_ASSERT_EQ(setitimer(ITIMER_REAL, &timer, &saved_timer), 0);
	nv_mainloop();
	(void)setitimer(ITIMER_REAL, &saved_timer, NULL);
	(void)sigaction(SIGALRM, &saved_alrm, NULL);
	T_ASSERT_EQ(nvml_fake.get_temp_calls, 0);
	T_ASSERT_EQ(nvml_fake.get_temp_v_calls, 0);
	T_ASSERT_EQ(nvml_fake.set_speed_calls, 0);
	T_ASSERT_EQ(test_bfs_read_seq(&value, &seq), 0);
	T_ASSERT_EQ(value, 0);
	/* one publish: the binaryfs seqlock bumps seq twice (odd while writing,
	 * even once the value is consistent) */
	T_ASSERT_EQ(seq, 2);
	test_free_devices();
	return 0;
}
