#include <stdint.h>

void print(const char *text) {
    asm volatile (
        "push %0\n\t"
        "mov $0x0010744c, %%eax\n\t"
        "call %%eax\n\t"
        "add $4, %%esp"
        :
        : "r"(text)
        : "eax", "memory"
    );
}

void input(char *buffer) {
    asm volatile (
        "pushl %0\n\t"
        "movl $0x0010b25f, %%eax\n\t"
        "call *%%eax\n\t"
        "addl $4, %%esp"
        :
        : "r"(buffer)
        : "eax", "ecx", "edx", "cc", "memory"
    );
}
