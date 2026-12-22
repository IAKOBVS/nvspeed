/* F9: an IPC temperature-write failure terminates the daemon, although the
 * readers (cfan, dwmblocks-fast) tolerate a missing or stale writer.
 *
 * The child calls the real nv_temp_write() with pwrite() forced to return 0.
 * Before the fix the write failure runs DIE_GRACEFUL and the child exits with
 * EXIT_FAILURE; after the fix it logs the error and returns -1, so the child
 * exits 0 and the daemon keeps running.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f9_ipc_write_nonfatal
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

int
main(void)
{
	char path[] = NVSPEED_TEST_TMPDIR "/nvspeed-f9-XXXXXX";
	int fd = mkstemp(path);
	pid_t pid;
	int status = 0;
	char *err;

	T_ASSERT(fd >= 0);
	close(fd);
	test_reset_all();
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		unsigned int old_len = 0;
		int child_fd = open(path, O_WRONLY);
		if (test_child_stderr(TEST_ERR) != 0 || child_fd < 0)
			_exit(77);
		test_pwrite_zero = 1;
		nv_ret = NVML_ERROR_UNKNOWN;
		(void)nv_temp_write(child_fd, 55, &old_len);
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return 1;
	printf("F9 IPC write-failure repro\n");
	printf("child exit status: %d\n",
	       WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status));
	err = test_read_file(TEST_ERR, NULL);
	printf("child stderr: %s", err ? err : "<none>\n");
	free(err);
	unlink(path);
	return 0;
}
