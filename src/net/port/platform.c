#include "kernel.h"
#include "drivers/sleep/sleep.h"
/* PIT is configured to 1000 Hz by TOUR. A millisecond is a millisecond.
 * Unless someone changes the timer frequency. Please don't. */
uint32_t sys_now(void) { return (uint32_t)get_ticks(); }
/* Non-cryptographic PRNG: fine for this experimental stack, NOT TLS. */
unsigned int tour_net_rand(void) {
    static uint32_t state = 0x544f5552;
    state ^= sys_now();
    if (!state) state = 1;
    state ^= state << 13; state ^= state >> 17; state ^= state << 5;
    return state;
}
// TOUR already has strchr. We do not need two bloody copies.
char *strstr(const char *s, const char *needle) {
    size_t n = strlen(needle);
    if (!n) return (char *)s;
    for (; *s; ++s) if (!strncmp(s, needle, n)) return (char *)s;
    return 0;
}
size_t strnlen(const char *s, size_t max) {
    size_t n = 0; while (n < max && s[n]) ++n; return n;
}
