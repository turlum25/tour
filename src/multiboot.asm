[bits 32]

section .text._start
global _start
extern kernel_main
extern multiboot_capture_ram

extern __bss_start
extern __bss_end

_start:
    cli
    cld
    mov esp, 0x90000
    and esp, 0xFFFFFFF0

    ; Multiboot2:
    ; EAX = boot magic
    ; EBX = address of Multiboot information structure
    push ebx
    push eax

    ; Clear BSS
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    call multiboot_capture_ram
    add esp, 8

    call kernel_main

.halt:
    cli
    hlt
    jmp .halt


section .multiboot
align 8

    MULTIBOOT2_MAGIC    equ 0xE85250D6
    MULTIBOOT2_ARCH     equ 0
    MULTIBOOT2_LENGTH   equ header_end - header_start
    MULTIBOOT2_CHECKSUM equ -(MULTIBOOT2_MAGIC + MULTIBOOT2_ARCH + MULTIBOOT2_LENGTH)

header_start:
    dd MULTIBOOT2_MAGIC
    dd MULTIBOOT2_ARCH
    dd MULTIBOOT2_LENGTH
    dd MULTIBOOT2_CHECKSUM

    ; Framebuffer request: 1280x720, 32bpp
    dw 5
    dw 0
    dd 20
    dd 1280
    dd 720
    dd 32
    dd 0

    ; Request memory map information (tag type 6)
    dw 1
    dw 0
    dd 12
    dd 6
    dd 0

    ; End tag
    align 8
    dw 0
    dw 0
    dd 8



header_end:
