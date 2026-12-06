bits 32
global _main

_main:
    mov eax, 0x00107414
    push msg
    call eax
    add esp, 4

    mov eax, 0x0010b227 
    push buffer
    call eax
    add esp, 4

    mov eax, 0x00107414
    push buffer
    call eax
    add esp, 4

    ret

section .data
msg db "ELF says hello", 10, 0

section .bss
buffer resb 256
