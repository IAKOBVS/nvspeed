#define NVSPEED_TEST_MAIN nv_sig_setup_installs_handlers
#include "nvspeed_fixture.h"

static int
check_action(int signum, void (*handler)(int))
{
	struct sigaction sa;
	T_ASSERT_EQ(sigaction(signum, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == handler);
	T_ASSERT((sa.sa_flags & SA_RESTART) == 0);
	T_ASSERT_EQ(sigismember(&sa.sa_mask, signum), 0);
	return 0;
}

int
test_spec_nv_sig_setup_installs_handlers(void)
{
	nv_sig_setup();
	if (check_action(SIGTERM, nv_sig_handler))
		return 1;
	if (check_action(SIGINT, nv_sig_handler))
		return 1;
	if (check_action(SIGHUP, nv_sig_handler))
		return 1;
	if (check_action(SIGQUIT, nv_sig_handler))
		return 1;
	if (check_action(SIGPIPE, SIG_IGN))
		return 1;
	return 0;
}
