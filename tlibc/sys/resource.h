#ifndef _TLIBC_SYS_RESOURCE_H
#define _TLIBC_SYS_RESOURCE_H
#include "time.h"
typedef unsigned long rlim_t;
struct rlimit { rlim_t rlim_cur, rlim_max; };
#define RLIM_INFINITY (~0UL)
#define RLIMIT_CPU 0
#define RLIMIT_FSIZE 1
#define RLIMIT_DATA 2
#define RLIMIT_STACK 3
#define RLIMIT_CORE 4
#define RLIMIT_NOFILE 7
#define RLIM_NLIMITS 8
static inline int getrlimit(int r, struct rlimit *l) { (void)r; if(l){l->rlim_cur=l->rlim_max=RLIM_INFINITY;} return 0; }
static inline int setrlimit(int r, const struct rlimit *l) { (void)r; (void)l; return 0; }
#endif
