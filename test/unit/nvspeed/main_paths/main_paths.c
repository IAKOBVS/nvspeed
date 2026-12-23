#define NVSPEED_TEST_MAIN main_paths
#include "nvspeed_fixture.h"

struct test_main_case {
	const char *label;
	int argc;
	const char *argv[3];
	int expect_failure;
	const char *needle;
	const char *expect_evidence;
	const char *expect_stdout;
};

int
test_spec_main_paths(void)
{
	const struct test_main_case cases[] = {
		{"main medium", 2, {"nvspeed", "--medium", NULL}, 0, NULL, "medium",
		 "nvspeed: using medium fan speed.\n"},
		{"main high", 2, {"nvspeed", "--high", NULL}, 0, NULL, "high",
		 "nvspeed: using high fan speed.\n"},
		{"main default curve", 1, {"nvspeed", NULL, NULL}, 0, NULL, "medium", ""},
		{"main too many args", 3, {"nvspeed", "--medium", "--high"}, 1, "Usage: nvspeed", NULL, ""},
		{"main unknown arg", 2, {"nvspeed", "--help", NULL}, 1, "Usage: nvspeed", NULL, ""},
		{"main init failure", 1, {"nvspeed", NULL, NULL}, 1, "nvspeed:", NULL, ""},
	};
	for (unsigned int c = 0; c < LEN(cases); ++c) {
		pid_t pid;
		test_reset_all();
		fflush(stdout);
		pid = fork();
		T_ASSERT(pid >= 0);
		if (pid == 0) {
			int fd;
			fflush(stdout);
			if (test_child_stderr(TEST_ERR) != 0)
				_exit(77);
			fd = open(TEST_CLI_STDOUT, O_CREAT | O_TRUNC | O_WRONLY, 0644);
			if (fd < 0 || dup2(fd, STDOUT_FILENO) < 0)
				_exit(78);
			close(fd);
			nvml_fake_reset();
			if (c == 5)
				nvml_fake.fail_init = 1;
			nv_quit = 1;
			(void)NVSPEED_TEST_PRODUCTION_MAIN((int)cases[c].argc, (char **)cases[c].argv);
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
		if (test_expect_child(cases[c].label, pid,
		                      cases[c].expect_failure ? EXIT_FAILURE : EXIT_SUCCESS,
		                      cases[c].needle) != 0)
			return 1;
		if (cases[c].expect_evidence) {
			char *evidence = test_read_file(TEST_EVIDENCE, NULL);
			T_ASSERT(evidence != NULL);
			T_ASSERT_STR(evidence, cases[c].expect_evidence);
			free(evidence);
		} else {
			T_ASSERT(access(TEST_EVIDENCE, F_OK) != 0);
		}
		{
			char *out = test_read_file(TEST_CLI_STDOUT, NULL);
			T_ASSERT(out != NULL);
			T_ASSERT_STR(out, cases[c].expect_stdout);
			free(out);
		}
	}
	return 0;
}
