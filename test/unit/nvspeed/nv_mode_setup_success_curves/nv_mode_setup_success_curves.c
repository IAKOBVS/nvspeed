#define NVSPEED_TEST_MAIN nv_mode_setup_success_curves
#include "nvspeed_fixture.h"

int
test_spec_nv_mode_setup_success_curves(void)
{
	char curve_path[256];
	char *content;
	const char *names[3] = {"medium\n", "high\n", "unknown\n"};
	const unsigned char *curves[3] = {nv_table_temptospeed_med, nv_table_temptospeed_high, test_low_curve};
	for (int i = 0; i < 3; ++i) {
		struct stat st;
		test_reset_all();
		snprintf(curve_path, sizeof curve_path, "%s/%s", NVSPEED_PATH, NVSPEED_FILE_CURVE);
		if (i == 2)
			T_ASSERT_EQ(test_write_file(curve_path, names[2]), 0);
		nv_temptospeed = curves[i];
		nv_mode_setup();
		T_ASSERT_EQ(access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK), 0);
		T_ASSERT_EQ(stat(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, &st), 0);
		T_ASSERT_EQ(st.st_mode & 0777, 0600);
		T_ASSERT_EQ(sys_chmod_real_fn(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, 0644), 0);
		content = test_read_file(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, NULL);
		T_ASSERT(content != NULL);
		T_ASSERT_EQ(content[0], '\0');
		free(content);
		T_ASSERT_EQ(stat(curve_path, &st), 0);
		if (i != 2) {
			content = test_read_file(curve_path, NULL);
			T_ASSERT(content != NULL);
			T_ASSERT_STR(content, names[i]);
			free(content);
		} else {
			content = test_read_file(curve_path, NULL);
			T_ASSERT(content != NULL);
			T_ASSERT_STR(content, "unknown\n");
			free(content);
		}
		T_ASSERT_EQ(st.st_mode & 0777, 0644);
		/* The curve is permissioned through its descriptor, not by path. */
		T_ASSERT_EQ(test_chmod_calls, 0);
	}
	return 0;
}
