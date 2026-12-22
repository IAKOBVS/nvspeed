/* F10: signal handling is incomplete and uses signal() instead of sigaction().
 *
 * After nv_sig_setup() this prints the installed disposition for the
 * termination signals and for SIGPIPE, then forks a child that writes to a
 * pipe whose read end is closed: with SIGPIPE left at its default the child is
 * killed by the kernel instead of seeing EPIPE.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#define NVSPEED_TEST_MAIN f10_signal_handling
#include "nvspeed_fixture.h"

static void
show(const char *name, int signum)
{
	struct sigaction sa;

	if (sigaction(signum, NULL, &sa) != 0) {
		printf("%s: <sigaction failed>\n", name);
		return;
	}
	if (sa.sa_handler == SIG_IGN)
		printf("%s: SIG_IGN\n", name);
	else if (sa.sa_handler == SIG_DFL)
		printf("%s: SIG_DFL\n", name);
	else
		printf("%s: handler flags=0x%x SA_RESTART=%d\n", name,
		       (unsigned int)sa.sa_flags, (sa.sa_flags & SA_RESTART) != 0);
}

int
main(void)
{
	int fds[2];
	int status = 0;
	pid_t pid;
	ssize_t n;

	test_reset_all();
	nv_sig_setup();
	printf("F10 signal-handling repro (after nv_sig_setup)\n");
	show("SIGTERM", SIGTERM);
	show("SIGINT", SIGINT);
	show("SIGHUP", SIGHUP);
	show("SIGQUIT", SIGQUIT);
	show("SIGPIPE", SIGPIPE);
	if (pipe(fds) != 0)
		return 1;
	close(fds[0]);
	pid = fork();
	if (pid < 0)
		return 1;
	if (pid == 0) {
		ssize_t w = write(fds[1], "x", 1);
		_exit(w < 0 ? 0 : 2);
	}
	close(fds[1]);
	if (waitpid(pid, &status, 0) != pid)
		return 1;
	if (WIFSIGNALED(status))
		printf("child writing to a closed pipe: killed by signal %d\n",
		       WTERMSIG(status));
	else
		printf("child writing to a closed pipe: exit %d (EPIPE handled)\n",
		       WEXITSTATUS(status));
	(void)n;
	return 0;
}
