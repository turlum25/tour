#ifndef _TLIBC_TIME_H
#define _TLIBC_TIME_H

typedef unsigned int time_t;
typedef unsigned int clock_t;

#define NULL ((void *)0)
#define CLOCKS_PER_SEC 1000

static inline time_t time(time_t *tloc) {
    time_t t;
    asm volatile ("mov $15, %%eax; int $0x80" : "=a"(t) : : "memory");
    if (tloc) *tloc = t;
    return t;
}

static inline clock_t clock(void) {
    return (clock_t)(time(NULL) * CLOCKS_PER_SEC);
}

#endif
