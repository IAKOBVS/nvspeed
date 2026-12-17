#ifndef NVSPEED_NOTEMP_FIXTURE_H
#define NVSPEED_NOTEMP_FIXTURE_H 1

#include "test.h"
#include "fake_nvml.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../config.h"

#undef NVML_HEADER
#define NVML_HEADER "test/include/fake_nvml.h"
#undef NVSPEED_PATH
#define NVSPEED_PATH NVSPEED_TEST_TMPDIR "/nvspeed-notemp"
#undef NVSPEED_PRINT_TEMP
#define NVSPEED_PRINT_TEMP 0

#define NVSPEED_FIXTURE_PASTE_(a, b) a##b
#define NVSPEED_FIXTURE_PASTE(a, b) NVSPEED_FIXTURE_PASTE_(a, b)

#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wunused-function"
#	pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#define NVSPEED_TEST_PRODUCTION_MAIN NVSPEED_FIXTURE_PASTE(spec_main_nvspeed_, NVSPEED_TEST_MAIN)
#define main NVSPEED_TEST_PRODUCTION_MAIN
#include "../../nvspeed.c"
#undef main

static void
test_cleanup_notemp(void)
{
	unlink(NVSPEED_PATH "/" NVSPEED_FILE_TEMP);
	rmdir(NVSPEED_PATH);
}

static void
test_stop_after_one_read(void)
{
	nv_quit = 1;
}
#if defined(__GNUC__) || defined(__clang__)
#	pragma GCC diagnostic pop
#endif

#endif
