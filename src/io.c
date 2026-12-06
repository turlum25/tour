#include "headers/io.h"
#include "kernel.h"

unsigned short inw(unsigned short port)
{
    unsigned short result;

    __asm__ volatile (
        "inw %1, %0"
        : "=a"(result)
        : "Nd"(port)
    );

    return result;
}

void outw(unsigned short port, unsigned short value)
{
    __asm__ volatile (
        "outw %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

unsigned int inl(unsigned short port)
{
    unsigned int result;

    __asm__ volatile (
        "inl %1, %0"
        : "=a"(result)
        : "Nd"(port)
    );

    return result;
}

void outl(unsigned short port, unsigned int value)
{
    __asm__ volatile (
        "outl %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}
