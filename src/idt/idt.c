#include "idt.h"
#include "../headers/print.h"
#include "../drivers/sleep/sleep.h"
#include "../headers/stdint.h"
#include "../headers/stddef.h"
#include "../system/task.h"
#include "../mm/paging.h"


struct idt_entry idt[256];
struct idt_ptr idtp;

extern void idt_load(unsigned int);
extern void keyboard_stub();
extern void linux_syscall_handler();
extern void* isr_stub_table[32];
extern void timer_stub();

void idt_set_gate(
    int n,
    unsigned int handler,
    unsigned short selector,
    unsigned char flags
)
{
    idt[n].base_low = handler & 0xFFFF;
    idt[n].selector = selector;
    idt[n].zero = 0;
    idt[n].flags = flags;
    idt[n].base_high = (handler >> 16) & 0xFFFF;
}

typedef struct {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t vector, error_code;
    uint32_t eip, cs, eflags, user_esp, user_ss;
} __attribute__((packed)) regs_t;

void isr_exception_handler(regs_t *r)
{
    if (r->vector == 14) {
        uint32_t fault_addr;
        asm volatile("mov %%cr2, %0" : "=r"(fault_addr));
        if (paging_handle_page_fault(fault_addr, r->error_code)) {
            return;
        }
    }

    if ((r->cs & 3u) == 3u) {
        uint32_t u_cr2;
        asm volatile("mov %%cr2, %0" : "=r"(u_cr2));
        print_text("\nUser process fault EXC="); print_uint(r->vector);
        print_text(" EIP=0x"); print_hex(r->eip);
        print_text(" CR2=0x"); print_hex(u_cr2);
        print_text(" ERR=0x"); print_hex(r->error_code);
        print_text("\n");
        task_exit(128 + (int)r->vector);
    }


    uint32_t cr2, cr3;
    asm volatile("mov %%cr2, %0" : "=r"(cr2));
    asm volatile("mov %%cr3, %0" : "=r"(cr3));

    print_text("\nEXC "); print_uint(r->vector);
    print_text(" ERR="); print_hex(r->error_code);
    print_text(" EIP="); print_hex(r->eip);
    print_text(" CS=");  print_hex(r->cs);
    print_text("\nEAX="); print_hex(r->eax);
    print_text(" EBX="); print_hex(r->ebx);
    print_text(" ECX="); print_hex(r->ecx);
    print_text(" EDX="); print_hex(r->edx);
    print_text("\nESI="); print_hex(r->esi);
    print_text(" EDI="); print_hex(r->edi);
    print_text(" EBP="); print_hex(r->ebp);
    print_text(" UESP="); print_hex(r->user_esp);
    print_text("\nCR2="); print_hex(cr2);
    print_text(" CR3="); print_hex(cr3);
    print_text("\nSystem halted.\n");

    asm volatile("cli");
    while (1) {
        asm volatile("hlt");
    }
}


void idt_init()
{
    for (int i = 0; i < 256; i++) {
        idt[i].base_low = 0;
        idt[i].base_high = 0;
        idt[i].selector = 0;
        idt[i].flags = 0;
        idt[i].zero = 0;
    }

    for (int i = 0; i < 32; i++) {
        idt_set_gate(i, (unsigned int)isr_stub_table[i], 0x08, 0x8E);
    }

    idt_set_gate(32, (unsigned int)timer_stub, 0x08, 0x8E); 

    idt_set_gate(33, (unsigned int)keyboard_stub, 0x08, 0x8E);
    idt_set_gate(128, (unsigned int)linux_syscall_handler, 0x08, 0xEE);

    idtp.limit = sizeof(idt) - 1;
    idtp.base = (unsigned int)&idt;

    idt_load((unsigned int)&idtp);
}

static unsigned int sched_ticks = 0;
void irq0_handler(unsigned int interrupted_cs) {
    timer_handler();
    if (++sched_ticks >= 10) {
        sched_ticks = 0;
        if ((interrupted_cs & 3u) == 3u) task_schedule();
    }
}
