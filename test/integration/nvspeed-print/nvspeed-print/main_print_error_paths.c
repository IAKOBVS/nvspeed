#define NVSPEED_TEST_MAIN main_print_error_paths
#include "nvspeed_print_fixture.h"

static int
test_main_error_case(int which, const char *needle)
{
	pid_t pid;

	test_reset_print();
	T_ASSERT_EQ(test_write_file(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, "medium\n"), 0);
	fflush(stdout);
	pid = fork();
	T_ASSERT(pid >= 0);
	if (pid == 0) {
		int fd = open(PRINT_TEST_ERR, O_CREAT | O_TRUNC | O_WRONLY, 0644);
		if (fd < 0)
			_exit(77);
		if (dup2(fd, STDERR_FILENO) < 0)
			_exit(78);
		close(fd);
		if (which == 1)
			test_read_fail = 1;
		else
			test_close_fail = 1;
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
		T_ASSERT(strstr(err, needle) != NULL);
		free(err);
	}
	return 0;
}

static int
test_print_table_all_markers(void)
{
	unsigned char table[sizeof(nv_table_temptospeed_med)];
	char *output;
	int saved;

	test_reset_print();
	memset(table, 33, sizeof table);
	table[0] = 0;
	table[1] = 9;
	table[2] = 10;
	table[3] = 99;
	table[4] = 100;
	T_ASSERT_EQ(test_capture_begin(PRINT_TEST_OUT, &saved), 0);
	print_table(table);
	test_capture_end(saved);
	output = test_read_file(PRINT_TEST_OUT, NULL);
	T_ASSERT(output != NULL);
	T_ASSERT(strstr(output, "x 0%") != NULL);
	T_ASSERT(strstr(output, "x 9%") != NULL);
	T_ASSERT(strstr(output, "x 10%") != NULL);
	T_ASSERT(strstr(output, "x 99%") != NULL);
	T_ASSERT(strstr(output, "x 100%") != NULL);
	free(output);
	return 0;
}

int
test_spec_main_print_error_paths(void)
{
	if (test_main_error_case(1, "error reading") != 0)
		return 1;
	if (test_main_error_case(2, "error closing") != 0)
		return 1;
	if (test_print_table_all_markers() != 0)
		return 1;
	return 0;
}
