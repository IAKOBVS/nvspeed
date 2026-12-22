/* NEW-09: DIE_ERRNO(nv_ret, errno) evaluates errno after the macro's
 * fprintf(), so an errno-clobbering stdio call makes the diagnostic report
 * the wrong error.
 *
 * libc may set errno even when a call succeeds, so the macro must capture its
 * err argument before printing. This repro replaces fprintf with a stub that
 * clobbers errno (as a failing or allocating stdio call can) to make the
 * ordering deterministic, then reports what nv_exit received.
 *
 * Standalone reproduction; not part of the default suite. Build/run
 * instructions are in README.md next to this file.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>

static int reported;

static int
clobbering_fprintf(FILE *stream, const char *format, ...)
{
	(void)stream;
	(void)format;
	errno = EBADF;
	return 0;
}

#define fprintf clobbering_fprintf

static void
nv_exit(int ret, int err)
{
	(void)ret;
	reported = err;
}

#include "macros.h"

int
main(void)
{
	errno = EINVAL;
	DIE_ERRNO(0, errno);
	printf("reported errno: %d, expected: %d (EINVAL)\n", reported, EINVAL);
	return reported == EINVAL ? 0 : 1;
}
