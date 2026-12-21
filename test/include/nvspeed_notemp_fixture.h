#ifndef NVSPEED_NOTEMP_FIXTURE_H
#define NVSPEED_NOTEMP_FIXTURE_H 1

#include "test.h"
#include "fake_nvml.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../config.h"

#undef NVML_HEADER
#define NVML_HEADER "test/include/fake_nvml.h"
#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-notemp"
#undef NVSPEED_PRINT_TEMP
#define NVSPEED_PRINT_TEMP 0
#undef NVSPEED_TEMP_BFS
#define NVSPEED_TEMP_BFS 0
#define NOTEMP_TEST_ERR NVSPEED_TEST_TMPDIR "/nvspeed-notemp-stderr.log"

#define NVSPEED_FIXTURE_PASTE_(a, b) a##b
#define NVSPEED_FIXTURE_PASTE(a, b) NVSPEED_FIXTURE_PASTE_(a, b)

#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wunused-function"
#	pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#if NVSPEED_TEST_GCOV
/* Forked children leave through _Exit/_exit, which skip atexit: flush gcov
 * counters explicitly so coverage of child-only error paths is recorded. */
void __gcov_dump(void);
static void
test_gcov__Exit(int code)
{
	__gcov_dump();
	_Exit(code);
}
static void
test_gcov__exit(int code)
{
	__gcov_dump();
	_exit(code);
}
#	define _Exit test_gcov__Exit
#	define _exit test_gcov__exit
#	include "coverage_inline.h"
#endif
#define NVSPEED_TEST_PRODUCTION_MAIN NVSPEED_FIXTURE_PASTE(spec_main_nvspeed_, NVSPEED_TEST_MAIN)
#define main NVSPEED_TEST_PRODUCTION_MAIN
#include "../../nvspeed.c"
#undef main

static void
test_cleanup_notemp(void)
{
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	rmdir(NVSPEED_PATH);
}

static void
test_stop_after_one_read(void)
{
	nv_quit = 1;
}

static int
test_child_stderr(const char *path)
{
	fflush(stdout);
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	if (fd < 0)
		return -1;
	if (dup2(fd, STDERR_FILENO) < 0) {
		close(fd);
		return -1;
	}
	close(fd);
	return 0;
}

static int
test_expect_child(const char *label, pid_t pid, int expected_status, const char *needle)
{
	int status = 0;
	int fd;
	char buf[4096];
	ssize_t n;
	if (waitpid(pid, &status, 0) != pid) {
		fprintf(stderr, "FAIL: %s: waitpid\n", label);
		return 1;
	}
	if (!WIFEXITED(status) || WEXITSTATUS(status) != expected_status) {
		fprintf(stderr, "FAIL: %s: status=%d\n", label, status);
		return 1;
	}
	if (needle == NULL)
		return 0;
	fd = open(NOTEMP_TEST_ERR, O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "FAIL: %s: no stderr capture\n", label);
		return 1;
	}
	n = read(fd, buf, sizeof buf - 1);
	close(fd);
	buf[n > 0 ? n : 0] = '\0';
	if (strstr(buf, needle) == NULL) {
		fprintf(stderr, "FAIL: %s: stderr %s\n", label, buf);
		return 1;
	}
	return 0;
}
#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic pop
#endif

#endif
