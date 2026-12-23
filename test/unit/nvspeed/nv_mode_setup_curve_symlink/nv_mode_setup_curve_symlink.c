#define NVSPEED_TEST_MAIN nv_mode_setup_curve_symlink
#include "nvspeed_fixture.h"

/* Not one of the built-in tables: nv_mode_setup() writes the curve file only
 * for the medium/high tables, so a custom FAN_CURVE_DEFAULT (F6 config) skips
 * the O_EXCL write and reaches the O_NOFOLLOW chmod guard this test targets. */
static const unsigned char test_custom_curve[NVSPEED_CURVE_LEN];

int
test_spec_nv_mode_setup_curve_symlink(void)
{
	pid_t pid;
	int result;
	test_reset_all();
	T_ASSERT_EQ(symlink("curve-target", NVSPEED_PATH "/" NVSPEED_FILE_CURVE), 0);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		nv_temptospeed = test_custom_curve;
		if (test_child_stderr(TEST_ERR) != 0)
			_exit(77);
		nv_mode_setup();
		_exit(0);
	}
	result = test_expect_child("curve symlink", pid, EXIT_FAILURE, "can't chmod");
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	return result;
}
