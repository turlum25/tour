#ifndef CONTROL_H
#define CONTROL_H

// system/control.h

// 10/26/2026

// This code is part of TOUR.

// You can distribute it, do whatever you want.

// I don't give two damns if you hardbrick your computer with it.

// Use QEMU for testing stuff, then comes computer

// You can use this by itself. BUT copy kernel.h , OR

// Make the contents of /vga.c into a header.

#include <stdint.h>
#include "../kernel.h"

int reboot(void) {
    __asm__ volatile ("cli");

    struct __attribute__((packed)) {
        uint16_t limit;
        uint32_t base;
    } zero_idt = {0, 0};

    __asm__ volatile ("lidt %0" : : "m"(zero_idt));
    __asm__ volatile ("int $3");

    while (1) {
        __asm__ volatile ("hlt");
    }
}

static void print_register_hex(uint32_t value) {
    static const char digits[] = "0123456789ABCDEF";
    char text[9];

    for (unsigned i = 0; i < 8; ++i) {
        unsigned shift = 28 - (i * 4);
        text[i] = digits[(value >> shift) & 0xF];
    }

    text[8] = '\0';
    printcol(text, VGA_COLOR_WHITE);
}

void DumpRegisters(void) {
    uint32_t eax, ebx, ecx, edx, esp, ebp, esi, edi;
    uint32_t eip, eflags;

    __asm__ volatile (
        "movl %%edi, %0\n\t"
        "movl %%esi, %1\n\t"
        "movl %%ebp, %2\n\t"
        "movl %%esp, %3\n\t"
        "movl %%ebx, %4\n\t"
        "movl %%edx, %5\n\t"
        "movl %%ecx, %6\n\t"
        "movl %%eax, %7\n\t"
        "pushfl\n\t"
        "popl %8\n\t"
        "call 1f\n\t"
        "1: popl %9\n\t"
        : "=m"(edi), "=m"(esi), "=m"(ebp), "=m"(esp),
          "=m"(ebx), "=m"(edx), "=m"(ecx), "=m"(eax),
          "=m"(eflags), "=m"(eip)
        :
        : "memory"
    );

    printcol("\nEAX: ", VGA_COLOR_WHITE);
    print_register_hex(eax);
    printcol("  EBX: ", VGA_COLOR_WHITE);
    print_register_hex(ebx);
    printcol("  ECX: ", VGA_COLOR_WHITE);
    print_register_hex(ecx);
    printcol("  EDX: ", VGA_COLOR_WHITE);
    print_register_hex(edx);

    printcol("\nESP: ", VGA_COLOR_WHITE);
    print_register_hex(esp);
    printcol("  EBP: ", VGA_COLOR_WHITE);
    print_register_hex(ebp);
    printcol("  ESI: ", VGA_COLOR_WHITE);
    print_register_hex(esi);
    printcol("  EDI: ", VGA_COLOR_WHITE);
    print_register_hex(edi);

    printcol("\nEIP: ", VGA_COLOR_YELLOW);
    print_register_hex(eip);
    printcol("  EFLAGS: ", VGA_COLOR_WHITE);
    print_register_hex(eflags);

    printcol("\n", VGA_COLOR_WHITE);
}

void panic(const char *reason, int retnum) {
    __asm__ volatile ("cli");

    printcol("[panic] ", VGA_COLOR_RED);

    if (reason != 0) {
        printcol(reason, VGA_COLOR_RED);
    }

    printcol(" , return code ", VGA_COLOR_RED);
    printcolvar((uint32_t)retnum, 1, VGA_COLOR_RED);

    printcol("\n[panic] [log] Dumping registers\n", VGA_COLOR_RED);
    DumpRegisters();

    printcol("\n[panic] Halting computer.\n", VGA_COLOR_RED);

    while (1) {
        __asm__ volatile ("hlt");
    }
}

#endif /* CONTROL_H */