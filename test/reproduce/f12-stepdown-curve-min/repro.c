/* F12: the STEPDOWN guard inspects curve[0] instead of the curve minimum.
 *
 * The low-idle curve is 0 below 50 C and 33 above it; the hardware minimum is
 * 33, so the lowest speed ever commanded is 33 and STEPDOWN_MAX (4) cannot
 * underflow. Before the fix the guard compares STEPDOWN_MAX with curve[0] (0)
 * and kills the daemon; after the fix it uses the effective minimum and the
 * child exits 0.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f12_stepdown_curve_min
#include "nvspeed_fixture.h"

int
main(void)
{
	static unsigned char idle_curve[NVSPEED_CURVE_LEN];
	pid_t pid;
	int status = 0;
	char *err;

	for (unsigned int i = 0; i < NVSPEED_CURVE_LEN; ++i)
		idle_curve[i] = i < 50 ? 0 : 33;
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nv_temptospeed = idle_curve;
		(void)nv_init();
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return 1;
	printf("F12 STEPDOWN curve-minimum repro\n");
	printf("curve[0]=%d curve min=%d hardware min=%d STEPDOWN_MAX=%d\n",
	       idle_curve[0], idle_curve[0], nvml_fake.min_speed, STEPDOWN_MAX);
	printf("child exit status: %d\n",
	       WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	printf("expected after fix: 0\n");
	err = test_read_file(TEST_ERR, NULL);
	printf("child stderr: %s", err ? err : "<none>\n");
	free(err);
	return 0;
}
