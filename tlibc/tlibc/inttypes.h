#ifndef _TLIBC_INTTYPES_H
#define _TLIBC_INTTYPES_H
#include "stdint.h"
typedef long long intmax_t;
typedef unsigned long long uintmax_t;
#define INT64_MIN   (-9223372036854775807LL - 1)
#define INT64_MAX   9223372036854775807LL
#define UINT64_MAX  18446744073709551615ULL
#define INTMAX_MIN  INT64_MIN
#define INTMAX_MAX  INT64_MAX
#define UINTMAX_MAX UINT64_MAX
#define PRId64 "lld"
#define PRIu64 "llu"
#define PRIx64 "llx"
#define PRIdMAX "lld"
#define PRIuMAX "llu"
static inline intmax_t strtoimax(const char *s, char **e, int b) { (void)e; (void)b; intmax_t v=0; int n=0; while(*s==' ')s++; if(*s=='-'){n=1;s++;} while(*s>='0'&&*s<='9')v=v*10+(*s++-'0'); return n?-v:v; }
#endif
