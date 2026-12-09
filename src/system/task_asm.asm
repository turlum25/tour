bits 32
section .text

global task_switch
global task_ring3_trampoline
global task_ring0_trampoline

extern tss_entry
extern task_current_kstack_top
extern task_current_entry
extern task_current_user_stack
extern task_exit

task_switch:
    push ebp
    push ebx
    push esi
    push edi

    mov eax, [esp + 20]
    mov edx, [esp + 24]
    mov ecx, [esp + 28]
    mov ebx, [esp + 32]

    mov [eax], esp
    mov esp, edx
    mov [tss_entry + 4], ebx

    mov eax, cr3
    cmp eax, ecx
    je .same_cr3
    mov cr3, ecx

.same_cr3:
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret

task_ring3_trampoline:
    call task_current_entry
    mov ebx, eax
    call task_current_user_stack
    mov ecx, eax

    mov dx, 0x23
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx

    push dword 0x23
    push ecx
    pushfd
    pop edx
    or edx, 0x200
    push edx
    push dword 0x1B
    push ebx
    iretd

task_ring0_trampoline:
    call task_current_entry
    sti
    call eax

    push eax
    call task_exit

    cli
.hang:
    hlt
    jmp .hang
