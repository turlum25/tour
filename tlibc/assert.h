#ifndef _TLIBC_ASSERT_H
#define _TLIBC_ASSERT_H
#include "stdio.h"
#include "stdlib.h"
#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
#define assert(expr) ((expr) ? (void)0 : (fprintf(stderr, "Assertion failed: %s (%s:%d)\n", #expr, __FILE__, __LINE__), abort()))
#endif
#endif
