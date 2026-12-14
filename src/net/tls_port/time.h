#ifndef TOUR_TLS_TIME_H
#define TOUR_TLS_TIME_H
typedef long long time_t;
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
    int tm_wday, tm_yday, tm_isdst;
};
time_t tour_tls_time(time_t *out);
#endif
