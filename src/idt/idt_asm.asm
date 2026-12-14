section .bss
saved_esp: resd 1

section .text
global idt_load
global keyboard_stub
global timer_stub
global isr_stub_table
global linux_syscall_handler
global asm_enter_ring3
global elf32_exit_to_kernel

extern keyboard_handler
extern isr_exception_handler
extern linux_syscall_dispatch
extern irq0_handler

idt_load:
    mov eax, [esp+4]
    lidt [eax]
    ret

%macro ISR_NOERR 1
global isr%1
isr%1:
    push dword 0
    push dword %1
    jmp isr_common_stub
%endmacro

%macro ISR_ERR 1
global isr%1
isr%1:
    push dword %1
    jmp isr_common_stub
%endmacro

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_NOERR 21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_NOERR 29
ISR_NOERR 30
ISR_NOERR 31

isr_common_stub:
    pusha
    push ds
    push es
    push fs
    push gs

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push esp
    cld
    call isr_exception_handler
    add esp, 4

    pop gs
    pop fs
    pop es
    pop ds
    popa
    add esp, 8
    iretd

isr_stub_table:
    dd isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7
    dd isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15
    dd isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23
    dd isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31

keyboard_stub:
    pusha
    push ds
    push es
    push fs
    push gs

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    cld
    call keyboard_handler

    mov al, 0x20
    out 0x20, al

    pop gs
    pop fs
    pop es
    pop ds
    popa
    iretd

timer_stub:
    pusha
    push ds
    push es
    push fs
    push gs

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov al, 0x20
    out 0x20, al

    cld
    push dword [esp + 52]
    call irq0_handler
    add esp, 4

    pop gs
    pop fs
    pop es
    pop ds
    popa
    iretd

linux_syscall_handler:
    push eax
    push ecx
    push edx
    push ebx
    push ds
    push es
    push fs
    push gs

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push edx
    push ecx
    push ebx
    push dword [esp + 40]
    cld
    call linux_syscall_dispatch
    add esp, 16


    pop gs
    pop fs
    pop es
    pop ds
    pop ebx
    pop edx
    pop ecx
    add esp, 4
    iretd

asm_enter_ring3:
    mov eax, [esp + 4]
    mov ecx, [esp + 8]

    push ebp
    push ebx
    push esi
    push edi
    mov [saved_esp], esp

    cli
    mov dx, 0x23
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx

    push 0x23
    push ecx
    pushfd
    pop edx
    or edx, 0x200
    push edx
    push 0x1B
    push eax
    iretd

elf32_exit_to_kernel:
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov esp, [saved_esp]
    pop edi
    pop esi
    pop ebx
    pop ebp
    sti
    ret
