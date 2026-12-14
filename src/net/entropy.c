#include "kernel.h"

// gotta check if the cpu even supports this shit
static int cpu_has_rdrand(void)
{
    uint32_t a, b, c, d, old, changed;
    __asm__ volatile("pushfl; popl %0" : "=r"(old));
    changed = old ^ (1u << 21);
    __asm__ volatile("pushl %0; popfl" :: "r"(changed) : "cc");
    __asm__ volatile("pushfl; popl %0" : "=r"(changed));
    __asm__ volatile("pushl %0; popfl" :: "r"(old) : "cc");
    if (!((changed ^ old) & (1u << 21))) return 0;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0), "c"(0));
    if (a < 1) return 0;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    return !!(c & (1u << 30));
}

int tour_secure_random(void *dst, unsigned len)
{
    unsigned char *p = dst;
    if (!cpu_has_rdrand()) return 0;
    while (len) {
        uint32_t word;
        unsigned char ok = 0;
        // fuck this if it fails 32 times just give up
        for (unsigned tries = 0; tries < 32 && !ok; ++tries) {
            __asm__ volatile("rdrand %0; setc %1" : "=r"(word), "=qm"(ok) :: "cc");
        }
        if (!ok) return 0;
        unsigned n = len < 4 ? len : 4;
        memcpy(p, &word, n);
        p += n;
        len -= n;
    }
    return 1;
}
