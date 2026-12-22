#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

/**
 * @brief Byte length of the medium curve table, used as the row count.
 *
 * @pre nv_table_temptospeed_med is an unsigned char array in config.h.
 * @return size_t Number of entries rendered by print_table.
 * @post Expansion is a compile-time constant.
 * @par Side Effects:
 *   None; no runtime evaluation.
 * @par Threading and Reentrancy:
 *   Pure compile-time expansion; safe in any context.
 *
 * @note Also bounds the high and default tables, which must match in length.
 * @anchor spec_macro_table_len
 */
#define table_len sizeof(nv_table_temptospeed_med)
typedef char nv_print_curve_len_high_must_match_medium[
	sizeof(nv_table_temptospeed_high) == table_len ? 1 : -1];
typedef char nv_print_curve_len_default_must_match_medium[
	sizeof(FAN_CURVE_DEFAULT) == table_len ? 1 : -1];
/**
 * @brief Alias for the medium fan curve table.
 *
 * @pre nv_table_temptospeed_med is defined in config.h.
 * @return void Expansion names a static curve array.
 * @post find_curve returns this alias for the "medium" curve name.
 * @par Side Effects:
 *   None; no runtime evaluation.
 * @par Threading and Reentrancy:
 *   Pure compile-time alias; safe in any context.
 *
 * @note Compared by pointer identity in tests.
 * @anchor spec_macro_FAN_CURVE_MEDIUM
 */
#define FAN_CURVE_MEDIUM nv_table_temptospeed_med
/**
 * @brief Alias for the high fan curve table.
 *
 * @pre nv_table_temptospeed_high is defined in config.h.
 * @return void Expansion names a static curve array.
 * @post find_curve returns this alias for the "high" curve name.
 * @par Side Effects:
 *   None; no runtime evaluation.
 * @par Threading and Reentrancy:
 *   Pure compile-time alias; safe in any context.
 *
 * @note Compared by pointer identity in tests.
 * @anchor spec_macro_FAN_CURVE_HIGH
 */
#define FAN_CURVE_HIGH nv_table_temptospeed_high

/**
 * @brief print_table: render a fan curve table as ASCII to stdout.
 *
 * Prints rows for temperatures 0..table_len-1 with fan speed markers and a
 * percentage axis footer.
 *
 * @pre table points to at least table_len readable unsigned char entries.
 * @param const unsigned char *table Fan curve table indexed by temperature.
 *
 * @return void No value is returned.
 * @post Curve visualization has been written to stdout.
 * @par Side Effects:
 *   Writes formatted output to stdout.
 * @par Threading and Reentrancy:
 *   Reentrant if stdout is synchronized externally; reads only input table.
 *
 * @note Output format is intended for human inspection/debugging.
 * @anchor spec_print_table_nvspeed_print
 */
static void
print_table(const unsigned char *table)
{
	for (unsigned int i = 0; i < table_len; ++i) {
		const char *space;
		if (i <= 9)
			space = "  ";
		else if (i <= 99)
			space = " ";
		else
			space = "";
		printf("%s%dc ", space, i);
		unsigned int speed = table[i];
		for (unsigned int j = 0; j <= 100; ++j) {
			if (j == speed) {
				printf("x %u%%", speed);
				if (speed <= 9)
					j += 3;
				else if (speed <= 99)
					j += 4;
				else
					j += 5;
			} else {
				putchar('-');
			}
		}
		putchar('\n');
	}
	printf("     ");
	for (unsigned int i = 0; i <= 100; ++i) {
		if (i % 5 == 0) {
			const char *space;
			if (i <= 9)
				space = "   ";
			else if (i <= 99)
				space = "  ";
			else
				space = " ";
			printf("%u%s ", i, space);
			if (i <= 9)
				i += 3;
			else if (i <= 99)
				i += 4;
			else
				i += 5;
		}
	}
	putchar('\n');
}

/**
 * @brief find_curve: determine the active fan curve from the runtime curve file.
 *
 * Reads NVSPEED_PATH/NVSPEED_FILE_CURVE, strips a trailing newline, and returns
 * the matching curve table pointer; defaults to FAN_CURVE_DEFAULT.
 *
 * @pre Runtime curve file exists and is readable when daemon is running.
 *
 * @return const unsigned char * Pointer to the selected static fan curve table.
 * @post On success, returns a valid curve table pointer; on read/open/close error, process exits.
 * @par Side Effects:
 *   Opens/reads/closes curve file; writes errors to stderr; may exit on failure.
 * @par Threading and Reentrancy:
 *   Reentrant aside from filesystem/process-global errno; returns pointer to static table.
 *
 * @note Unknown curve names fall back to FAN_CURVE_DEFAULT.
 * @anchor spec_find_curve_nvspeed_print
 */
static const unsigned char *
find_curve(void)
{
	int fd = open(NVSPEED_PATH "/" NVSPEED_FILE_CURVE, O_RDONLY);
	if (fd == -1) {
		fprintf(stderr, "nvspeed: can't open %s. Is the daemon running?\n",
		        NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
		exit(EXIT_FAILURE);
	}
	char curve[256] = {0};
	int read_sz = read(fd, curve, sizeof(curve) - 1);
	if (read_sz < 0) {
		fprintf(stderr, "nvspeed: error reading %s.\n",
		        NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
		exit(EXIT_FAILURE);
	}
	if (close(fd) == -1) {
		fprintf(stderr, "nvspeed: error closing %s.\n",
		        NVSPEED_PATH "/" NVSPEED_FILE_CURVE);
		exit(EXIT_FAILURE);
	}
	char *p = strchr(curve, '\n');
	if (p)
		*p = '\0';
	const unsigned char *table = FAN_CURVE_DEFAULT;
	if (!strcmp(curve, "medium"))
		table = FAN_CURVE_MEDIUM;
	else if (!strcmp(curve, "high"))
		table = FAN_CURVE_HIGH;
	return table;
}

/**
 * @brief main: print the currently active nvspeed fan curve.
 *
 * Resolves the active curve with find_curve and renders it with print_table.
 *
 * @pre No arguments required; runtime curve file should be present.
 *
 * @return int Returns 0 on success.
 * @post Active curve table has been printed to stdout, or process exited on curve read failure.
 * @par Side Effects:
 *   Reads runtime curve file and writes table to stdout/stderr.
 * @par Threading and Reentrancy:
 *   Program entry point; not reentrant.
 *
 * @note Depends on nvspeed daemon having created the curve file.
 * @anchor spec_main_nvspeed_print
 */
int
main()
{
	print_table(find_curve());
	return 0;
}
