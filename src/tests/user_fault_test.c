/* SPDX-License-Identifier: MIT -- verifies CPU supervisor-only mapping. */
void _start(void) {
 volatile unsigned x=*(volatile unsigned*)0x100000u;
 (void)x;
 __asm__ volatile("int $0x80"::"a"(1u),"b"("FAIL: read kernel memory from ring 3\n"):"memory","cc");
 __asm__ volatile("int $0x80"::"a"(5u),"b"(1u):"memory","cc");
 for(;;){}
}
