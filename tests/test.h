#ifndef NVSPEED_TEST_H
#define NVSPEED_TEST_H

#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifndef NVSPEED_TEST_TMPDIR
# ifdef P_tmpdir
#  define NVSPEED_TEST_TMPDIR P_tmpdir "/nvspeed-tests"
# else
#  define NVSPEED_TEST_TMPDIR "nvspeed-tests"
# endif
#endif

#define T_ASSERT(cond) do { if (!(cond)) { fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)
#define T_ASSERT_EQ(actual, expected) do { long long _a = (long long)(actual); long long _e = (long long)(expected); if (_a != _e) { fprintf(stderr, "FAIL: %s:%d: %s == %s (%lld != %lld)\n", __FILE__, __LINE__, #actual, #expected, _a, _e); return 1; } } while (0)
#define T_ASSERT_STR(actual, expected) do { const char *_a = (const char *)(actual); const char *_e = (const char *)(expected); if (strcmp(_a, _e) != 0) { fprintf(stderr, "FAIL: %s:%d: %s != %s\n", __FILE__, __LINE__, #actual, #expected); return 1; } } while (0)
#define T_ASSERT_MEM(actual, expected, len) do { const void *_a = (const void *)(actual); const void *_e = (const void *)(expected); size_t _n = (size_t)(len); if (memcmp(_a, _e, _n) != 0) { fprintf(stderr, "FAIL: %s:%d: %s bytes != %s\n", __FILE__, __LINE__, #actual, #expected); return 1; } } while (0)
#define T_RUN(fn) do { int _r = fn(); if (_r) { fprintf(stderr, "FAILED: %s\n", #fn); return _r; } printf("ok: %s\n", #fn); } while (0)

#endif
