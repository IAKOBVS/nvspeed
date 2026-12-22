/* F11: zero-GPU startup depends on calloc(0) returning non-NULL.
 *
 * With no GPU present nv_device_count is 0, and nv_init() calls
 * calloc(0, sizeof(*nv)). glibc returns a unique pointer for that, but C
 * allows NULL, and the code treats NULL as fatal. The fixture's calloc shim
 * returns NULL to model such a libc.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f11_zero_gpu_calloc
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
		nvml_fake.device_count = 0;
		/* Simulate a libc whose calloc(0) returns NULL. */
		test_calloc_fail = 1;
		(void)nv_init();
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return 1;
	printf("F11 zero-GPU calloc(0) repro\n");
	printf("device_count=0, calloc(0) -> NULL\n");
	printf("child exit status: %d\n",
	       WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	printf("expected after fix: 0\n");
	err = test_read_file(TEST_ERR, NULL);
	printf("child stderr: %s", err ? err : "<none>\n");
	free(err);
	return 0;
}
