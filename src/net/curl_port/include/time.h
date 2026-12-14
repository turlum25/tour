#ifndef TOUR_CURL_TIME_H
#define TOUR_CURL_TIME_H
#include "net/tls_port/time.h"
struct timespec {time_t tv_sec; long tv_nsec;};
#define CLOCK_MONOTONIC 1
#define time tour_tls_time
int clock_gettime(int,struct timespec *);
struct tm *gmtime_r(const time_t *,struct tm *);
#endif
