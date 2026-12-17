#define NVSPEED_TEST_MAIN main_cli_modes
#include "nvspeed_fixture.h"

int
test_spec_main_cli_modes(void)
{
	const char *args[6][3] = {
		{"nvspeed", "--medium", NULL},
		{"nvspeed", "--high", NULL},
		{"nvspeed", NULL, NULL},
		{"nvspeed", "--medium", "--high"},
		{"nvspeed", "--help", NULL},
		{"nvspeed", "--high", "extra"}
	};
	for (int c = 0; c < 6; ++c) {
		int argc = (c == 2) ? 1 : (c == 3 || c == 5 ? 3 : 2);
		int expect_failure = (c == 3 || c == 4 || c == 5);
		const char *expected_stdout = "";
		char *out;
		char *evidence;
		pid_t pid;
		test_reset_all();
		if (c == 0)
			expected_stdout = "nvspeed: using medium fan speed.\n";
		else if (c == 1)
			expected_stdout = "nvspeed: using high fan speed.\n";
		fflush(stdout);
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			fflush(stdout);
			int fd = open(TEST_CLI_STDOUT, O_CREAT | O_TRUNC | O_WRONLY, 0644);
			if (test_child_stderr(TEST_ERR) != 0 || fd < 0)
				_exit(77);
			if (dup2(fd, STDOUT_FILENO) < 0)
				_exit(78);
			close(fd);
			nvml_fake_reset();
			nv_quit = 1;
			(void)NVSPEED_TEST_PRODUCTION_MAIN(argc, (char **)args[c]);
			fflush(stdout);
			fd = open(TEST_EVIDENCE, O_CREAT | O_TRUNC | O_WRONLY, 0644);
			if (fd >= 0) {
				const char *mark = nv_temptospeed == nv_table_temptospeed_med ? "medium" :
				                   nv_temptospeed == nv_table_temptospeed_high ? "high" : "default";
				(void)write(fd, mark, strlen(mark));
				close(fd);
			}
			_exit(0);
		}
		{
			char cli_label[32];
			snprintf(cli_label, sizeof cli_label, "main CLI case %d", c);
			if (test_expect_child(cli_label, pid,
			                      expect_failure ? EXIT_FAILURE : EXIT_SUCCESS,
			                      expect_failure ? "Usage: nvspeed" : NULL) != 0)
				return 1;
		}
		out = test_read_file(TEST_CLI_STDOUT, NULL);
		T_ASSERT(out != NULL);
		if (expect_failure) {
			T_ASSERT_EQ(out[0], '\0');
			T_ASSERT(access(TEST_EVIDENCE, F_OK) != 0);
		} else {
			T_ASSERT_STR(out, expected_stdout);
			evidence = test_read_file(TEST_EVIDENCE, NULL);
			T_ASSERT(evidence != NULL);
			T_ASSERT_STR(evidence, c == 1 ? "high" : "medium");
			free(evidence);
		}
		free(out);
	}
	return 0;
}
