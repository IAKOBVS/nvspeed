/* F8: startup is fatal when a GPU has no fan control (fanless/laptop GPU).
 *
 * Device 0 is a normal fan-controlled GPU; device 1 reports
 * NVML_ERROR_NOT_SUPPORTED for the fan queries, as fanless GPUs do. Before
 * the fix nv_init() runs DIE_GRACEFUL and the child exits with EXIT_FAILURE;
 * after the fix the device is skipped and the child exits 0.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f8_fanless_gpu
#include "nvspeed_fixture.h"

int
main(void)
{
	pid_t pid;
	int status = 0;
	char *err;

	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nvml_fake_reset();
		nvml_fake.device_count = 2;
		nvml_fake.num_fans[0] = 1;
		nvml_fake.unsupported_mask = 1u << 1;
		(void)nv_init();
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return 1;
	printf("F8 fanless-GPU startup repro\n");
	printf("device 0: fan control, device 1: fanless (NVML_ERROR_NOT_SUPPORTED)\n");
	printf("child exit status: %d\n",
	       WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	printf("expected after fix: 0\n");
	err = test_read_file(TEST_ERR, NULL);
	printf("child stderr: %s", err ? err : "<none>\n");
	free(err);
	return 0;
}
