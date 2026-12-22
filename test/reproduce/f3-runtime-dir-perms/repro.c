/* F3/NEW-04: the runtime dir is created 0777 and the curve file is chmod()ed
 * by path, so a local user who can write NVSPEED_PATH can redirect the root
 * chmod() to an arbitrary file through a symlink.
 *
 * Part A runs the real nv_mode_setup() with umask(0) and reports the created
 * directory mode (0777 before, 0700 after the fix).
 * Part B pre-creates NVSPEED_PATH and a curve symlink to a victim file, then
 * runs nv_mode_setup() again: the path chmod() follows the symlink and changes
 * the victim's mode before the fix.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f3_runtime_dir_perms
#include "nvspeed_fixture.h"

#include <sys/wait.h>

static const unsigned char custom_curve[NVSPEED_CURVE_LEN] = {0};

static int
run_setup_child(void)
{
	pid_t pid;
	int status = 0;
	fflush(NULL);
	pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		umask(0);
		nv_temptospeed = custom_curve;
		nv_mode_setup();
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	return 128 + WTERMSIG(status);
}

int
main(void)
{
	struct stat st;
	int status;

	test_reset_all();
	test_cleanup_paths();
	printf("F3/NEW-04 runtime dir repro\n");

	status = run_setup_child();
	T_ASSERT_EQ(stat(NVSPEED_PATH, &st), 0);
	printf("A: setup child exit %d, runtime dir mode %03o (expected 700 after fix)\n",
	       status, (unsigned)(st.st_mode & 0777));
	nv_mode_cleanup();
	test_cleanup_paths();

	T_ASSERT_EQ(mkdir(NVSPEED_PATH, 0700), 0);
	T_ASSERT_EQ(test_write_file(NVSPEED_TEST_TMPDIR "/victim", "x"), 0);
	T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_TEST_TMPDIR "/victim", 0600), 0);
	T_ASSERT_EQ(symlink(NVSPEED_TEST_TMPDIR "/victim",
	                    NVSPEED_PATH "/" NVSPEED_FILE_CURVE), 0);
	status = run_setup_child();
	T_ASSERT_EQ(stat(NVSPEED_TEST_TMPDIR "/victim", &st), 0);
	printf("B: setup child exit %d, victim mode %03o (expected 600 after fix)\n",
	       status, (unsigned)(st.st_mode & 0777));

	nv_mode_cleanup();
	test_cleanup_paths();
	(void)unlink(NVSPEED_TEST_TMPDIR "/victim");
	return 0;
}
