#include "kernel.h"
#include "mm/heap.h"
#include "drivers/sleep/sleep.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/entropy.h"
#include <time.h>
extern unsigned int sys_rtc_unix_time(void);
extern int tour_secure_random(void *, unsigned);

void *tour_tls_calloc(size_t n, size_t size)
{
    // dont let this shit overflow
    if (!n || !size || n > (size_t)0x7fffff00u / size) return 0;
    size_t total = n * size;
    void *p = kmalloc((unsigned)total);
    if (p) memset(p, 0, total);
    return p;
}
void tour_tls_free(void *p) { if (p) kfree(p); }
int mbedtls_hardware_poll(void *ctx, unsigned char *out, size_t len, size_t *olen)
{
    (void)ctx;
    *olen = 0;
    if (!tour_secure_random(out, (unsigned)len)) {
        for (volatile unsigned char *p = out; p < out + len; ++p) *p = 0;
        return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    }
    *olen = len;
    return 0;
}
time_t tour_tls_time(time_t *out)
{
    time_t t = sys_rtc_unix_time();
    if (out) *out = t;
    return t;
}
mbedtls_ms_time_t mbedtls_ms_time(void) { return (mbedtls_ms_time_t)get_ticks(); }
static int leap(unsigned y) { return !(y % 4) && ((y % 100) || !(y % 400)); }
struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *timep, struct tm *out)
{
    static const int months[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (!timep || !out || *timep < 0 || *timep > 253402300799LL) return 0;
    unsigned days = (unsigned)(*timep / 86400);
    unsigned seconds = (unsigned)(*timep % 86400);
    unsigned y = 1970, m = 0;
    memset(out, 0, sizeof(*out));
    out->tm_wday = (days + 4) % 7;
    // fuck leap years
    while (days >= (unsigned)(365 + leap(y))) { days -= 365 + leap(y); ++y; }
    out->tm_yday = days;
    while (m < 11) {
        unsigned count = months[m] + (m == 1 && leap(y));
        if (days < count) break;
        days -= count; ++m;
    }
    out->tm_year = y - 1900; out->tm_mon = m; out->tm_mday = days + 1;
    out->tm_hour = seconds / 3600; out->tm_min = (seconds / 60) % 60;
    out->tm_sec = seconds % 60;
    return out;
}

// fuck this glibc shit we have our own os
void mbedtls_platform_zeroize(void *buf, size_t len)
{
    volatile unsigned char *p = buf;

    while (len > 0) {
        *p++ = 0;
        len--;
    }
}
