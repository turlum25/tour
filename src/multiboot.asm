bits 32

section .text._start
global _start
global tss_entry
extern kernel_main
extern multiboot_capture_ram

extern __bss_start
extern __bss_end

_start:
    cli
    cld
    
    mov esp, 0x90000
    and esp, 0xFFFFFFF0

    push ebx
    push eax

    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    call multiboot_capture_ram
    add esp, 8
    lgdt [gdt_descriptior] ; Too lazy to fix typo but it works(TM)
    jmp 0x08:.reload_cs

.reload_cs:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov eax, tss_entry
    mov [gdt_tss + 2], ax
    shr eax, 16
    mov [gdt_tss + 4], al
    mov [gdt_tss + 7], ah
    mov ax, 0x28
    ltr ax


    call kernel_main


.halt:
    cli
    hlt
    jmp .halt

section .data

gdt_start:
	dq 0	

gdt_code:
	dw 0xFFFF
	dw 0
	db 0
	db 0x9A
	db 0xCF
	db 0

gdt_data:
	dw 0xFFFF
	dw 0
	db 0
	db 0x92
	db 0xCF
	db 0

gdt_user_code:
	dw 0xFFFF
	dw 0
	db 0
	db 0xFA
	db 0xCF
	db 0

gdt_user_data:
	dw 0xFFFF
	dw 0
	db 0
	db 0xF2
	db 0xCF
	db 0

gdt_tss:	
	dw 103
	dw 0
	db 0
	db 0x89
	db 0x00
	db 0

gdt_end:

gdt_descriptior:
	dw 0x2F
	dd gdt_start

align 16
tss_entry:
	dd 0
	dd 0x8F000	; esp0: Kernel stack used when Ring-3 triggers int 0x80
	dd 0x10		; ss0:  Kernel Data segment
	times 22 dd 0
	dw 0
	dw 104 ; I/O bitmap outside TSS limit: ring 3 cannot access device ports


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

    dw 5
    dw 0
    dd 20
    dd 1440
    dd 900
    dd 32
    dd 0

    dw 1
    dw 0
    dd 12
    dd 6
    dd 0

    align 8
    dw 0
    dw 0
    dd 8



header_end:
