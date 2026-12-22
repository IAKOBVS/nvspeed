/* AUDIT: the single-instance lock is released at the START of nv_cleanup().
 *
 * nv_cleanup() calls nv_mode_cleanup() first (unlink lock path + close lock
 * fd) and only then restores the fan policy and calls nvmlShutdown(). A second
 * nvspeed started in that window opens a fresh lock inode, acquires it, and
 * runs nvmlInit() while the first instance is still tearing NVML down and
 * restoring the automatic fan policy - which can undo the new instance's fan
 * settings.
 *
 * This repro blocks the first instance inside nvmlShutdown() with a fake NVML
 * hook, then runs the real nv_mode_setup() in a second process and reports
 * whether it was allowed to start. Standalone reproduction; not part of the
 * default suite. Build/run instructions are in README.md next to this file.
 */
#include "config.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#undef NVML_HEADER
#define NVML_HEADER "test/reproduce/audit-lock-release-race/fake_nvml_block.h"
#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-race"
#undef NVSPEED_TEMP_BFS
#define NVSPEED_TEMP_BFS 0
#undef NVSPEED_PRINT_TEMP
#define NVSPEED_PRINT_TEMP 0
#define main nvspeed_production_main
#include "../../../nvspeed.c"
#undef main

static void
clean_paths(void)
{
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP_BFS);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_LOCK);
	rmdir(NVSPEED_PATH);
}

int
main(void)
{
	int enter[2];
	int leave[2];
	pid_t first;
	pid_t second;
	int status;
	char c = 0;

	printf("AUDIT lock-release-before-shutdown repro\n");
	(void)mkdir(NVSPEED_TEST_TMPDIR, 0755);
	clean_paths();
	if (pipe(enter) != 0 || pipe(leave) != 0)
		return 77;
	fflush(NULL);
	first = fork();
	if (first < 0)
		return 77;
	if (first == 0) {
		close(enter[0]);
		close(leave[1]);
		fake_shutdown_enter_fd = enter[1];
		fake_shutdown_leave_fd = leave[0];
		nv_mode_setup();
		nv_inited = 1;
		nv_cleanup();
		_exit(0);
	}
	close(enter[1]);
	close(leave[0]);
	if (read(enter[0], &c, 1) != 1)
		return 77;
	printf("first instance: blocked inside nvmlShutdown (lock path %s)\n",
	       access(NVSPEED_PATH "/" NVSPEED_FILE_LOCK, F_OK) == 0 ? "still present" : "unlinked");
	fflush(NULL);
	second = fork();
	if (second < 0)
		return 77;
	if (second == 0) {
		nv_mode_setup();
		_exit(0);
	}
	if (waitpid(second, &status, 0) != second)
		return 77;
	printf("second instance nv_mode_setup: %s (exit %d)\n",
	       WIFEXITED(status) && WEXITSTATUS(status) == 0
	           ? "SUCCEEDED while the first is still shutting down"
	           : "refused (correct)",
	       WIFEXITED(status) ? WEXITSTATUS(status) : -1);
	(void)write(leave[1], "x", 1);
	(void)waitpid(first, &status, 0);
	close(enter[0]);
	close(leave[1]);
	clean_paths();
	printf("expected: the second instance is refused until the first finished cleanup\n");
	return 0;
}
