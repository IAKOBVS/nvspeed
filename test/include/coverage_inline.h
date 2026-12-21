#ifndef NVSPEED_COVERAGE_INLINE_H
#define NVSPEED_COVERAGE_INLINE_H 1

/*
 * Coverage builds compile every test source as its own translation unit, and
 * each one textually includes the production source. Forced inlining then
 * gives every call site (and every TU) a separate copy of a function, so gcov
 * reports a separate branch identity per copy and branch data can never merge
 * across TUs. Dropping the forced-inline attribute only for coverage builds
 * keeps one copy per TU, which lets gcovr merge the branch numbers and measure
 * the unique branches instead of the inlining artifacts.
 */
#include "../../macros.h"

#undef ATTR_INLINE
#define ATTR_INLINE

#endif
