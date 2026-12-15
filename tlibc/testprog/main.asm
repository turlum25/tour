bits 32
global _main

_main:
    mov eax, 0x00107419
    push hello
    call eax

hang:
    jmp hang

section .data
hello db "Hello from ELF!", 10, 0
