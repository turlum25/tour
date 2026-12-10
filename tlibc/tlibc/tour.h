#ifndef TOUR_H
#define TOUR_H

#include <stdint.h>

#define PRINT    0x00140cc8
#define INPUTASM 0x00144b73
#define SLEEP    0x001019ea

#define STR2(x) #x
#define STR(x) STR2(x)

static inline void r0print(const char *message) {
    asm volatile (
        "pushl %0\n\t"
        "movl $" STR(PRINT) ", %%eax\n\t"
        "call *%%eax\n\t"
        "addl $4, %%esp\n\t"
        :
        : "r"(message)
        : "eax", "ecx", "edx", "memory", "cc"
    );
}

static inline void r0input(char *buffer) {
    asm volatile (
        "pushl %0\n\t"
        "movl $" STR(INPUTASM) ", %%eax\n\t"
        "call *%%eax\n\t"
        "addl $4, %%esp\n\t"
        :
        : "r"(buffer)
        : "eax", "ecx", "edx", "memory", "cc"
    );
}

static inline void r0sleep(uint32_t seconds) {
    asm volatile (
        "pushl %0\n\t"
        "movl $" STR(SLEEP) ", %%eax\n\t"
        "call *%%eax\n\t"
        "addl $4, %%esp\n\t"
        :
        : "r"(seconds)
        : "eax", "ecx", "edx", "memory", "cc"
    );
}

static inline uint32_t r0strlen(const char *string) {
    uint32_t length = 0;

    while (string[length] != '\0')
        length++;

    return length;
}

#endif
