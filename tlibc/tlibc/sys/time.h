#ifndef _TLIBC_SYS_TIME_H
#define _TLIBC_SYS_TIME_H
#include "../time.h"
struct timeval { long tv_sec; long tv_usec; };
struct timezone { int tz_minuteswest; int tz_dsttime; };
static inline int gettimeofday(struct timeval *tv, void *tz) { (void)tz; if(tv){tv->tv_sec=time(0); tv->tv_usec=0;} return 0; }
#endif
