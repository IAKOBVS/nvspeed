#ifndef NVSPEED_PRINT_FIXTURE_H
#define NVSPEED_PRINT_FIXTURE_H 1

#include "test.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../../config.h"
#include "../../macros.h"

#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-print-it"

#define PRINT_TEST_ERR NVSPEED_TEST_TMPDIR "/nvspeed-print-stderr.log"
#define PRINT_TEST_OUT NVSPEED_TEST_TMPDIR "/nvspeed-print-stdout.log"

#define NVSPEED_FIXTURE_PASTE_(a, b) a##b
#define NVSPEED_FIXTURE_PASTE(a, b) NVSPEED_FIXTURE_PASTE_(a, b)

#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wunused-function"
#	pragma GCC diagnostic ignored "-Wunused-variable"
#endif
static ssize_t (*const sys_read_fn)(int, void *, size_t) = read;
static int (*const sys_close_fn)(int) = close;

static int test_read_fail;
static int test_close_fail;

static ssize_t
test_read(int fd, void *buf, size_t len)
{
	if (test_read_fail) {
		errno = EIO;
		return -1;
	}
	return sys_read_fn(fd, buf, len);
}

static int
test_close(int fd)
{
	int ret = sys_close_fn(fd);
	if (test_close_fail) {
		errno = EIO;
		return -1;
	}
	return ret;
}

#define read test_read
#define close test_close
#define NVSPEED_TEST_PRODUCTION_MAIN NVSPEED_FIXTURE_PASTE(spec_main_nvspeed_print_, NVSPEED_TEST_MAIN)
#define main NVSPEED_TEST_PRODUCTION_MAIN
#include "../../nvspeed-print.c"
#undef main
#undef close
#undef read
static const char test_footer[] =
    "     0    5    10   15   20   25   30   35   40   45   50   55   60   65   70   75   80   85   90   95   100  \n";

static void
test_cleanup_print(void)
{
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	rmdir(NVSPEED_PATH);
	unlink(PRINT_TEST_ERR);
	unlink(PRINT_TEST_OUT);
}

static void
test_reset_print(void)
{
	test_cleanup_print();
	mkdir(NVSPEED_TEST_TMPDIR, 0755);
	mkdir(NVSPEED_PATH, 0755);
	test_read_fail = 0;
	test_close_fail = 0;
	errno = 0;
}

static int
test_write_file(const char *path, const char *text)
{
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	ssize_t n;
	if (fd < 0)
		return -1;
	n = write(fd, text, strlen(text));
	close(fd);
	return n == (ssize_t)strlen(text) ? 0 : -1;
}

static char *
test_read_file(const char *path, size_t *out_len)
{
	char *buf = malloc(65536);
	size_t len = 0;
	ssize_t n;
	int fd = open(path, O_RDONLY);
	if (buf == NULL || fd < 0) {
		free(buf);
		return NULL;
	}
	while ((n = read(fd, buf + len, 65535 - len)) > 0) {
		len += (size_t)n;
		if (len >= 65535)
			break;
	}
	close(fd);
	buf[len] = '\0';
	if (out_len)
		*out_len = len;
	return buf;
}

static int
test_capture_begin(const char *path, int *saved)
{
	fflush(stdout);
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
	if (fd < 0)
		return -1;
	*saved = dup(STDOUT_FILENO);
	if (*saved < 0 || dup2(fd, STDOUT_FILENO) < 0) {
		close(fd);
		return -1;
	}
	close(fd);
	return 0;
}

static void
test_capture_end(int saved)
{
	fflush(stdout);
	dup2(saved, STDOUT_FILENO);
	close(saved);
}

static size_t
test_append_row(char *out, size_t pos, size_t cap, unsigned int idx,
                unsigned int speed, unsigned int before, unsigned int after)
{
	const char *space = idx <= 9 ? "  " : idx <= 99 ? " " : "";
	char marker[16];
	pos += (size_t)snprintf(out + pos, cap - pos, "%s%uc ", space, idx);
	(void)snprintf(marker, sizeof marker, "x %u%%", speed);
	for (unsigned int j = 0; j < before && pos < cap; ++j)
		out[pos++] = '-';
	pos += (size_t)snprintf(out + pos, cap - pos, "%s", marker);
	for (unsigned int j = 0; j < after && pos < cap; ++j)
		out[pos++] = '-';
	out[pos++] = '\n';
	return pos;
}

static size_t
test_append_curve(char *out, size_t cap, const unsigned char *table)
{
	size_t pos = 0;
	for (unsigned int i = 0; i < LEN(nv_table_temptospeed_med); ++i) {
		unsigned int speed = table[i];
		unsigned int before = speed <= 100 ? speed : 100;
		unsigned int after = 0;
		if (speed <= 9)
			after = speed <= 97 ? 97 - speed : 0;
		else if (speed <= 99)
			after = speed <= 96 ? 96 - speed : 0;
		pos = test_append_row(out, pos, cap, i, speed, before, after);
	}
	memcpy(out + pos, test_footer, sizeof test_footer);
	return pos + sizeof test_footer - 1;
}

static int
test_expect_boundary_rows(const char *output)
{
	unsigned int idx[5] = {0, 9, 10, 99, 100};
	unsigned int speed[5] = {0, 9, 10, 99, 100};
	unsigned int before[5] = {0, 9, 10, 99, 100};
	unsigned int after[5] = {97, 88, 86, 0, 0};
	char *lines[130];
	char *copy = malloc(strlen(output) + 1);
	size_t count = 0;
	char *p;
	if (copy == NULL)
		return 1;
	strcpy(copy, output);
	p = copy;
	while (p && count < 130) {
		lines[count++] = p;
		p = strchr(p, '\n');
		if (p)
			*p++ = '\0';
	}
	if (count != 122) {
		fprintf(stderr, "FAIL: expected 121 lines plus trailing newline, got %zu\n", count);
		free(copy);
		return 1;
	}
	for (unsigned int i = 0; i < 5; ++i) {
		char expected[256];
		size_t len = test_append_row(expected, 0, sizeof expected, idx[i], speed[i], before[i], after[i]);
		expected[len - 1] = '\0';
		if (strcmp(lines[idx[i]], expected) != 0) {
			fprintf(stderr, "FAIL: row %u: got [%s] expected [%s]\n", idx[i], lines[idx[i]], expected);
			free(copy);
			return 1;
		}
	}
	T_ASSERT_STR(lines[120], "     0    5    10   15   20   25   30   35   40   45   50   55   60   65   70   75   80   85   90   95   100  ");
	free(copy);
	return 0;
}


static int
test_find_curve_error_case(int which, const char *needle)
{
	pid_t pid;
	test_reset_print();
	if (which != 0)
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
		else if (which == 2)
			test_close_fail = 1;
		(void)find_curve();
		_exit(0);
	}
	{
		int status = 0;
		char *err;
		int ok = 1;
		T_ASSERT_EQ(waitpid(pid, &status, 0), pid);
		T_ASSERT(WIFEXITED(status));
		T_ASSERT_EQ(WEXITSTATUS(status), EXIT_FAILURE);
		err = test_read_file(PRINT_TEST_ERR, NULL);
		T_ASSERT(err != NULL);
		if (strstr(err, needle) == NULL) {
			fprintf(stderr, "FAIL: find_curve error %d stderr=%s\n", which, err);
			ok = 0;
		}
		free(err);
		return ok ? 0 : 1;
	}
}


#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic pop
#endif

#endif
