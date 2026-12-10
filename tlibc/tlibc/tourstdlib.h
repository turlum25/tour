// THIS IS ONLY FOR SRC/MAIN.C
// you can use it but don't remove it

#ifndef _TOUR_STDLIB_H
#define _TOUR_STDLIB_H

typedef unsigned int       size_t;
typedef unsigned int       uintptr_t;
typedef unsigned char      uint8_t;
typedef unsigned int       uint32_t;
typedef unsigned long long uint64_t;

#define NULL     ((void *)0)
#define SIZE_MAX 0xFFFFFFFFu

static uint32_t _rand_seed = 1;

static inline int abs(int x) {
    return x < 0 ? -x : x;
}

static inline void srand(uint32_t seed) {
    _rand_seed = seed ? seed : 1;
}

static inline int rand(void) {
    _rand_seed = _rand_seed * 1103515245u + 12345u;
    return (int)((_rand_seed >> 16) & 0x7FFFu);
}

static inline int atoi(const char *str) {
    int result = 0;
    int sign = 1;

    while (*str == ' ')
        str++;

    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }

    while (*str >= '0' && *str <= '9') {
        result = result * 10 + (*str - '0');
        str++;
    }

    return result * sign;
}

#endif
