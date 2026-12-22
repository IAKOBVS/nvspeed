#define NVSPEED_TEST_MAIN nv_sig_setup_installs_handlers
#include "nvspeed_fixture.h"

int
test_spec_nv_sig_setup_installs_handlers(void)
{
	struct sigaction sa;
	nv_sig_setup();
	T_ASSERT_EQ(sigaction(SIGTERM, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGINT, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGHUP, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGQUIT, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == nv_sig_handler);
	T_ASSERT_EQ(sigaction(SIGPIPE, NULL, &sa), 0);
	T_ASSERT(sa.sa_handler == SIG_IGN);
	return 0;
}
