#ifndef _TLIBC_SYS_SYSCTL_H
#define _TLIBC_SYS_SYSCTL_H
#include "types.h"
#define CTL_USER     8
#define USER_CS_PATH 1
static inline int sysctl(const int *n, unsigned int nl, void *o, size_t *ol, const void *nw, size_t nwl) { (void)n;(void)nl;(void)o;(void)ol;(void)nw;(void)nwl; return -1; }
#endif
