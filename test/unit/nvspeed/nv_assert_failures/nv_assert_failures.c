#define NVSPEED_TEST_MAIN nv_assert_failures
#include "nvspeed_fixture.h"

#define ABORT_CASE(label, ...)                                \
	do {                                                  \
		pid_t abort_pid;                              \
		test_reset_all();                             \
		abort_pid = fork();                           \
		T_ASSERT(abort_pid >= 0);                     \
		if (abort_pid == 0) {                          \
			if (test_child_stderr(TEST_ERR) != 0)  \
				_exit(77);                    \
			signal(SIGABRT, test_abort_dump);      \
			__VA_ARGS__;                          \
			_exit(0);                             \
		}                                             \
		if (test_expect_child_abort(label, abort_pid) != 0) \
			return 1;                             \
	} while (0)

int
test_spec_nv_assert_failures(void)
{
	char *argv_one[] = {"nvspeed", NULL};
	unsigned int temp;

	ABORT_CASE("nv_nvmlDeviceGetTemperature null device",
	           (void)nv_nvmlDeviceGetTemperature(NULL, NVML_TEMPERATURE_GPU, &temp));
	ABORT_CASE("nv_nvmlDeviceGetTemperature null temp",
	           (void)nv_nvmlDeviceGetTemperature(nvml_fake_handle(0), NVML_TEMPERATURE_GPU, NULL));

	ABORT_CASE("nv_init non-null nv",
	           nv = calloc(1, sizeof(*nv));
	           if (nv == NULL)
		           _exit(78);
	           (void)nv_init());
	ABORT_CASE("nv_init null curve",
	           nv_temptospeed = NULL;
	           (void)nv_init());
	ABORT_CASE("nv_init null handle",
	           nvml_fake.null_handle = 1;
	           (void)nv_init());
	ABORT_CASE("nv_init min above max",
	           nvml_fake.min_speed = 100;
	           nvml_fake.max_speed = 33;
	           (void)nv_init());
	ABORT_CASE("nv_init fan speed above 100",
	           nvml_fake.fan_last[0] = 101;
	           (void)nv_init());

	ABORT_CASE("nv_mainloop null curve",
	           nv_temptospeed = NULL;
	           nv_quit = 1;
	           nv_mainloop());
	ABORT_CASE("nv_mainloop null devices",
	           nv_device_count = 1;
	           nv = NULL;
	           nv_quit = 1;
	           nv_mainloop());

	/* An above-999 reading from the main loop is clamped, not fatal: see
	 * nv_mainloop_over_max_temp. The writer itself still rejects it. */

#if NVSPEED_TEMP_BFS
	ABORT_CASE("nv_temp_bfs_write above 999",
	           (void)nv_temp_bfs_write(1000));
#endif

	ABORT_CASE("nv_puts_len null filename",
	           (void)nv_puts_len(NULL, O_CREAT, "a", 1));
	ABORT_CASE("nv_puts_len null buffer",
	           (void)nv_puts_len(NVSPEED_PATH "/nvspeed-assert-buf", O_CREAT, NULL, 1));

	ABORT_CASE("nv_mode_setup null curve",
	           nv_temptospeed = NULL;
	           nv_mode_setup());

	ABORT_CASE("main negative argc",
	           (void)NVSPEED_TEST_PRODUCTION_MAIN(-1, argv_one));
	ABORT_CASE("main null argv",
	           (void)NVSPEED_TEST_PRODUCTION_MAIN(0, NULL));
	ABORT_CASE("main null curve",
	           nv_temptospeed = NULL;
	           (void)NVSPEED_TEST_PRODUCTION_MAIN(1, argv_one));

	/* A custom default curve is valid: startup succeeds instead of aborting. */
	test_reset_all();
	{
		unsigned char custom_curve[NVSPEED_CURVE_LEN];
		memset(custom_curve, nv_table_temptospeed_med[0], sizeof custom_curve);
		nv_temptospeed = custom_curve;
		nv_ts.tv_sec = 0;
		nv_ts.tv_nsec = 0;
		nv_quit = 1;
		T_ASSERT_EQ(NVSPEED_TEST_PRODUCTION_MAIN(1, argv_one), EXIT_SUCCESS);
	}

	/* Zero devices with no device array covers the short-circuited
	 * nv_device_count == 0 side of the mainloop contract. */
	test_reset_all();
	nv_device_count = 0;
	nv = NULL;
	nv_quit = 1;
	nv_mainloop();
	test_close_temp_writers();

	/* 999 is the upper valid temperature bound: publishing must not abort. */
	test_reset_all();
	{
		unsigned int last = 0;
		unsigned int fans = 1;
		nvml_fake.temp[0] = 999;
		test_setup_devices(1, &last, &fans);
		test_run_loop(1);
#if NVSPEED_TEMP_BFS
		{
			int64_t value = -1;
			T_ASSERT_EQ(test_bfs_read(&value), 0);
			T_ASSERT_EQ(value, 999);
		}
#endif
		test_free_devices();
	}
	test_close_temp_writers();
	return 0;
}
