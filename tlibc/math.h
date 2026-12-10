#ifndef _TLIBC_MATH_H
#define _TLIBC_MATH_H

#define HUGE_VAL (__builtin_huge_val())
#define INFINITY (__builtin_inff())
#define NAN      (__builtin_nanf(""))

static inline double fabs(double x) {
    return x < 0.0 ? -x : x;
}

static inline float fabsf(float x) {
    return x < 0.0f ? -x : x;
}

static inline double floor(double x) {
    long long i = (long long)x;
    return (x < 0.0 && x != (double)i) ? (double)(i - 1) : (double)i;
}

static inline double ceil(double x) {
    long long i = (long long)x;
    return (x > 0.0 && x != (double)i) ? (double)(i + 1) : (double)i;
}

static inline double trunc(double x) {
    return (double)(long long)x;
}

static inline double round(double x) {
    return x >= 0.0 ? floor(x + 0.5) : ceil(x - 0.5);
}

static inline double modf(double x, double *iptr) {
    double i = trunc(x);
    if (iptr) *iptr = i;
    return x - i;
}

static inline double fmod(double x, double y) {
    if (y == 0.0) return 0.0;
    return x - trunc(x / y) * y;
}

static inline double sqrt(double x) {
    if (x <= 0.0) return 0.0;
    double res;
    __asm__ volatile ("fsqrt" : "=t"(res) : "0"(x));
    return res;
}

static inline double sin(double x) {
    double res;
    __asm__ volatile ("fsin" : "=t"(res) : "0"(x));
    return res;
}

static inline double cos(double x) {
    double res;
    __asm__ volatile ("fcos" : "=t"(res) : "0"(x));
    return res;
}

static inline double atan2(double y, double x) {
    double res;
    __asm__ volatile ("fpatan" : "=t"(res) : "0"(x), "u"(y) : "st(1)");
    return res;
}

static inline double pow(double base, double exp) {
    if (exp == 0.0) return 1.0;
    int neg = 0;
    long long e = (long long)exp;
    if ((double)e == exp) {
        if (e < 0) { neg = 1; e = -e; }
        double res = 1.0;
        while (e > 0) {
            if (e & 1) res *= base;
            base *= base;
            e >>= 1;
        }
        return neg ? 1.0 / res : res;
    }
    return 0.0;
}

static inline int isnan(double x) { return x != x; }
static inline int isinf(double x) { return !isnan(x) && isnan(x - x); }
static inline int isfinite(double x) { return !isnan(x) && !isinf(x); }

#endif
