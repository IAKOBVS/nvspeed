#define NVSPEED_TEST_MAIN main_print_missing_curve
#include "nvspeed_print_fixture.h"

int
test_spec_main_print_missing_curve(void)
{
	pid_t pid;
	char *output;
	size_t output_len = 0;
	test_reset_print();
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		int fd = open(PRINT_TEST_ERR, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		int out_fd = open(PRINT_TEST_OUT, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		if (fd < 0 || out_fd < 0)
			_exit(77);
		if (dup2(fd, STDERR_FILENO) < 0 || dup2(out_fd, STDOUT_FILENO) < 0)
			_exit(78);
		close(fd);
		close(out_fd);
		(void)NVSPEED_TEST_PRODUCTION_MAIN();
		_exit(0);
	}
	{
		int status = 0;
		char *err;
		T_ASSERT_EQ(waitpid(pid, &status, 0), pid);
		T_ASSERT(WIFEXITED(status));
		T_ASSERT_EQ(WEXITSTATUS(status), EXIT_FAILURE);
		err = test_read_file(PRINT_TEST_ERR, NULL);
		T_ASSERT(err != NULL);
		T_ASSERT(strstr(err, "Is the daemon running") != NULL);
		free(err);
	}
	output = test_read_file(PRINT_TEST_OUT, &output_len);
	T_ASSERT(output != NULL);
	T_ASSERT_EQ(output_len, 0);
	free(output);
	return 0;
}
