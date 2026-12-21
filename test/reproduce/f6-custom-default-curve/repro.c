/* F6: a custom FAN_CURVE_DEFAULT writes no curve file, then the unconditional
 * chmod() of the curve file aborts startup.
 *
 * config.h currently aliases FAN_CURVE_DEFAULT to the medium table, so a custom
 * default is modelled by assigning nv_temptospeed (initialised from
 * FAN_CURVE_DEFAULT in nvspeed.c:103) a user table that is neither the medium
 * nor the high table, exactly as a user config would.
 *
 * Child A calls nv_mode_setup() directly (release-like path): no curve branch
 * matches, chmod() fails with ENOENT and nv_exit() terminates.
 * Child B calls the real main() with the same curve: with ENABLE_ASSERTS the
 * assertion at nvspeed.c:937 aborts first.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f6_custom_default_curve
#include "nvspeed_fixture.h"

#include <sys/wait.h>

static const unsigned char custom_curve[NVSPEED_CURVE_LEN] = {0};

static int
run_child_setup(void)
{
	pid_t pid;
	fflush(NULL);
	pid = fork();
	int status = 0;
	if (pid < 0)
		return -1;
	if (pid == 0) {
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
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

static int
run_child_main(void)
{
	pid_t pid;
	fflush(NULL);
	pid = fork();
	int status = 0;
	if (pid < 0)
		return -1;
	if (pid == 0) {
		char *argv[] = {(char *)"nvspeed", NULL};
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_temptospeed = custom_curve;
		NVSPEED_TEST_PRODUCTION_MAIN(1, argv);
		_exit(0);
	}
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	return 128 + WTERMSIG(status);
}

static void
print_stderr(void)
{
	char *err = test_read_file(TEST_ERR, NULL);
	if (err != NULL) {
		printf("%s", err);
		free(err);
	}
}

int
main(void)
{
	int setup_status;
	int main_status;

	const unsigned char *custom = custom_curve;

	test_reset_all();
	printf("F6 custom FAN_CURVE_DEFAULT repro\n");
	printf("custom table is medium: %d, is high: %d\n",
	       custom == nv_table_temptospeed_med,
	       custom == nv_table_temptospeed_high);

	setup_status = run_child_setup();
	printf("nv_mode_setup() child: exit=%d\n", setup_status);
	printf("nv_mode_setup() child stderr:\n");
	print_stderr();
	printf("curve file left behind: %d\n",
	       access(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, F_OK) == 0);

	main_status = run_child_main();
	printf("main() child: exit=%d%s\n", main_status,
	       main_status > 128 ? " (killed by signal)" : "");
	printf("main() child stderr:\n");
	print_stderr();

	nv_mode_cleanup();
	test_cleanup_paths();
	return 0;
}
