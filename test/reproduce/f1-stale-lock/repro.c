/* F1: a stale O_EXCL lock file blocks every later start (no PID/liveness check).
 *
 * Standalone reproduction; not part of the default suite. Build/run instructions
 * are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f1_stale_lock
#include "nvspeed_fixture.h"

#include <sys/wait.h>

/* Run nv_mode_setup() in a child so its exit()/nv_exit() cannot end the repro.
 * Returns the child's exit code, or 128+signal when it was killed. */
static int
run_mode_setup(const char *err_path)
{
	pid_t pid;
	fflush(NULL);
	pid = fork();
	int status = 0;
	if (pid < 0)
		return -1;
	if (pid == 0) {
		if (err_path != NULL && test_child_stderr(err_path) != 0)
			_exit(77);
		nv_temptospeed = nv_table_temptospeed_med;
		nv_mode_setup();
		nv_mode_cleanup();
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	return 128 + WTERMSIG(status);
}

/* Start a child that takes the lock and stays alive until it is signalled. */
static pid_t
spawn_lock_holder(int *ready_fd)
{
	int fds[2];
	pid_t pid;
	if (pipe(fds) != 0)
		return -1;
	fflush(NULL);
	pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		char ready = 'r';
		close(fds[0]);
		nv_temptospeed = nv_table_temptospeed_med;
		nv_mode_setup();
		if (write(fds[1], &ready, 1) != 1)
			_exit(77);
		close(fds[1]);
		for (;;)
			pause();
	}
	close(fds[1]);
	*ready_fd = fds[0];
	return pid;
}

int
main(void)
{
	struct stat st;
	char ready;
	int ready_fd = -1;
	int status = 0;
	char *err;
	pid_t holder;
	int second;
	int third;

	test_reset_all();

	holder = spawn_lock_holder(&ready_fd);
	if (holder < 0 || read(ready_fd, &ready, 1) != 1) {
		printf("F1 repro setup failed\n");
		return 1;
	}
	close(ready_fd);

	/* The daemon is killed in a way that runs no cleanup handler. */
	kill(holder, SIGKILL);
	waitpid(holder, &status, 0);

	printf("F1 stale lock repro\n");
	printf("holder child terminated by signal: %d (SIGKILL=%d)\n",
	       WIFSIGNALED(status) ? WTERMSIG(status) : -1, SIGKILL);
	if (stat(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, &st) == 0)
		printf("lock file after kill: exists=1 size=%lld\n", (long long)st.st_size);
	else
		printf("lock file after kill: exists=0\n");

	second = run_mode_setup(TEST_ERR);
	printf("next start: exit=%d\n", second);
	err = test_read_file(TEST_ERR, NULL);
	if (err != NULL) {
		printf("next start stderr: %s", err);
		free(err);
	}

	/* Removing the file (not any liveness check) is what unblocks startup. */
	nv_mode_cleanup();
	third = run_mode_setup(NULL);
	printf("start after removing the stale lock: exit=%d\n", third);

	nv_mode_cleanup();
	test_cleanup_paths();
	return 0;
}
