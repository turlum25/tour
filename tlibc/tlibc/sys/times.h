#ifndef _TLIBC_SYS_TIMES_H
#define _TLIBC_SYS_TIMES_H
#include "../time.h"
struct tms { clock_t tms_utime, tms_stime, tms_cutime, tms_cstime; };
static inline clock_t times(struct tms *b) { if(b){b->tms_utime=b->tms_stime=b->tms_cutime=b->tms_cstime=0;} return clock(); }
#endif
