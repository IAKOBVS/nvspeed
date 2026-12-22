/* libFuzzer harness for nvspeed's pure parsing/formatting/ramp surface.
 *
 * Covers:
 *   - find_curve() curve-file parsing (nvspeed-print.c),
 *   - c_utoa_lt3_p() fixed-width number formatting (nvspeed.c),
 *   - nv_step() ramp-down (nvspeed.c).
 *
 * Not part of build.py's default graph: discover_test_groups() only scans
 * test/unit and test/integration. See test/fuzz/README.md.
 */
#define NVSPEED_TEST_MAIN fuzz_pure
/* Enable the legacy text backend so c_utoa_lt3_p/nv_temp_write are compiled. */
#define NVSPEED_TEST_TEXT_IPC 1
#include "nvspeed_fixture.h"

/* find_curve/print_table live in nvspeed-print.c; hide its main(). */
#define main nvspeed_print_production_main
#include "../../nvspeed-print.c"
#undef main

#include <stdint.h>
#include <sys/stat.h>

static const char fuzz_curve_path[] = NVSPEED_PATH "/" NVSPEED_FILE_CURVE;

static uint32_t
fuzz_u32(const uint8_t *data, size_t size, size_t off)
{
	uint32_t value = 0;
	size_t i;

	for (i = 0; i < 4 && off + i < size; ++i)
		value |= (uint32_t)data[off + i] << (8 * i);
	return value;
}

static void
fuzz_write_curve(const uint8_t *data, size_t size)
{
	size_t written = 0;
	int fd = open(fuzz_curve_path, O_CREAT | O_TRUNC | O_WRONLY, 0644);

	if (fd < 0)
		return;
	while (written < size) {
		ssize_t n = write(fd, data + written, size - written);
		if (n <= 0)
			break;
		written += (size_t)n;
	}
	close(fd);
}

int
LLVMFuzzerInitialize(int *argc, char ***argv)
{
	(void)argc;
	(void)argv;
	(void)mkdir(NVSPEED_TEST_TMPDIR, 0755);
	(void)mkdir(NVSPEED_PATH, 0755);
	return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	uint32_t speed = fuzz_u32(data, size, 0);
	uint32_t last = fuzz_u32(data, size, 4);
	unsigned int next = nv_step(speed, last);
	unsigned int low = last > STEPDOWN_MAX ? last - STEPDOWN_MAX : 0;
	unsigned int ceiling = speed > last ? speed : last;
	char buf[8];
	char expected[8];
	unsigned int num = speed % 1000;
	char *end = c_utoa_lt3_p(num, buf);
	int len = snprintf(expected, sizeof expected, "%u", num);

	/* nv_step postconditions (spec_nv_step in nvspeed.c). */
	if (next < speed || next < low || next > ceiling)
		abort();
	if (next != speed && next != low)
		abort();
	/* A converged speed is a fixed point. */
	if (nv_step(next, next) != next)
		abort();

	/* Formatting: decimal digits, no terminator, for 0..999. */
	if (end - buf != len || memcmp(buf, expected, (size_t)len) != 0)
		abort();

	/* Parsing: any byte string selects one of the three static tables. */
	if (size > 8) {
		const unsigned char *curve;
		fuzz_write_curve(data + 8, size - 8);
		curve = find_curve();
		if (curve != FAN_CURVE_MEDIUM && curve != FAN_CURVE_HIGH && curve != FAN_CURVE_DEFAULT)
			abort();
	}
	return 0;
}

#ifdef SEED_DRIVER
/* Plain driver used for the "before" coverage measurement: runs every seed
 * once without libFuzzer's coverage-guided loop. */
int
main(int argc, char **argv)
{
	int i;

	LLVMFuzzerInitialize(&argc, &argv);
	for (i = 1; i < argc; ++i) {
		FILE *fp = fopen(argv[i], "rb");
		long len;
		uint8_t *buf;
		size_t got;

		if (fp == NULL)
			return 1;
		if (fseek(fp, 0, SEEK_END) != 0 || (len = ftell(fp)) < 0 || fseek(fp, 0, SEEK_SET) != 0) {
			fclose(fp);
			return 1;
		}
		buf = malloc((size_t)len + 1);
		if (buf == NULL) {
			fclose(fp);
			return 1;
		}
		got = fread(buf, 1, (size_t)len, fp);
		fclose(fp);
		if (got != (size_t)len) {
			free(buf);
			return 1;
		}
		LLVMFuzzerTestOneInput(buf, got);
		free(buf);
	}
	return 0;
}
#endif
