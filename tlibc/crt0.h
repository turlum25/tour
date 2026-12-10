#ifndef _TLIBC_CRT0_H
#define _TLIBC_CRT0_H
#include "string.h"
extern int main(int argc, char **argv);
static char *_tlibc_default_argv[2] = { "prog", (char *)0 };
static void _tlibc_entry(void) {
    unsigned int *hdr = (unsigned int *)0xBFFFF000;
    int argc = 1;
    char **argv = _tlibc_default_argv;
    if (hdr[0] == 0x544F5552u && hdr[1] > 0 && hdr[1] < 64) {
        argc = (int)hdr[1];
        argv = (char **)(0xBFFFF010);
        hdr[0] = 0;
    }
    int ret = main(argc, argv);
    __asm__ volatile ("mov $5, %%eax; int $0x80" : : "b"(ret) : "memory");
    while (1);
}
__attribute__((naked)) void _start(void) {
    __asm__ volatile ("call _tlibc_entry\n\t1: jmp 1b");
}
#endif
