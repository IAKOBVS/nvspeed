#define NVSPEED_TEST_MAIN nv_sig_handler_sets_quit
#include "nvspeed_fixture.h"

int
test_spec_nv_sig_handler_sets_quit(void)
{
	const int signals[4] = {SIGTERM, SIGINT, SIGHUP, SIGQUIT};
	test_reset_all();
	nv_sig_setup();
	for (unsigned int i = 0; i < LEN(signals); ++i) {
		nv_quit = 0;
		T_ASSERT_EQ(raise(signals[i]), 0);
		T_ASSERT_EQ(nv_quit, 1);
	}
	for (unsigned int i = 0; i < LEN(signals); ++i)
		T_ASSERT(sys_signal_fn(signals[i], SIG_DFL) != SIG_ERR);
	return 0;
}
