#include "task.h"
#include "../mm/paging.h"
#include "../mm/heap.h"
#include "../mm/pmm.h"
#include "../elf/elf32.h"
#include "../headers/print.h"

#define TASK_DEBUG 0


static task_t tasks[MAX_TASKS];
static void *task_kstacks[MAX_TASKS];
static int network_slot = -1;
extern void network_poll(void);
#ifdef TOUR_SOCKET_PREVIEW
extern void tour_user_net_cleanup(int pid);
#endif
static int current_task = 0;
static int next_pid = 1;
static int multitasking_enabled = 0;

extern void task_switch(uint32_t *old_esp, uint32_t new_esp, uint32_t new_cr3, uint32_t new_kstack_top);
extern void task_ring3_trampoline(void);
extern void task_ring0_trampoline(void);

uint32_t task_current_kstack_top(void) { return tasks[current_task].kstack_top; }
uint32_t task_current_entry(void)      { return tasks[current_task].entry; }
uint32_t task_current_user_stack(void) { return tasks[current_task].user_stack; }
int      task_current_pid(void)        { return tasks[current_task].pid; }

void task_dump_debug(const char *tag)
{
    uint32_t cr0, cr2, cr3, esp;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    asm volatile("mov %%cr2, %0" : "=r"(cr2));
    asm volatile("mov %%cr3, %0" : "=r"(cr3));
    asm volatile("mov %%esp, %0" : "=r"(esp));

    print_text("[TASK DUMP: "); print_text(tag); print_text("]\n");
    print_text("  cur="); print_uint(current_task);
    print_text(" pid="); print_uint(tasks[current_task].pid);
    print_text(" CR3="); print_hex(cr3);
    print_text(" CR0="); print_hex(cr0);
    print_text(" CR2="); print_hex(cr2);
    print_text(" ESP="); print_hex(esp); print_text("\n");

    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state != TASK_UNUSED) {
            print_text("  slot "); print_uint(i);
            print_text(": pid="); print_uint(tasks[i].pid);
            print_text(" state="); print_uint(tasks[i].state);
            print_text(" ring="); print_uint(tasks[i].ring);
            print_text(" cr3="); print_hex(tasks[i].cr3);
            print_text(" entry="); print_hex(tasks[i].entry);
            print_text(" esp="); print_hex(tasks[i].esp);
            print_text(" ktop="); print_hex(tasks[i].kstack_top);
            print_text("\n");
        }
    }
}

void task_init(void)
{
    for (int i = 0; i < MAX_TASKS; i++) {
        tasks[i].state = TASK_UNUSED;
        tasks[i].pid = 0;
        tasks[i].ppid = -1;
        tasks[i].ring = 0;
        tasks[i].cr3 = 0;
        tasks[i].kstack_top = 0;
        tasks[i].waiting_for_pid = -1;
    }

    tasks[0].pid = 0;
    tasks[0].ppid = -1;
    tasks[0].ring = 0;
    tasks[0].state = TASK_RUNNING;
    tasks[0].cr3 = paging_get_kernel_directory();
    tasks[0].kstack_top = 0x8F000;
    tasks[0].waiting_for_pid = -1;

    current_task = 0;
    multitasking_enabled = 1;
}

void task_schedule(void)
{
    if (!multitasking_enabled) return;
    // Only free a dead task stack after switching away from it.
    for (int i = 1; i < MAX_TASKS; ++i) {
        if (i != current_task && tasks[i].state == TASK_ZOMBIE) {
            if (task_kstacks[i]) kfree(task_kstacks[i]);
            task_kstacks[i] = 0;
            tasks[i].state = TASK_UNUSED;
        }
    }

    int prev = current_task;
    int next = -1;

    for (int offset = 1; offset <= MAX_TASKS; offset++) {
        int idx = (prev + offset) % MAX_TASKS;
        if (tasks[idx].state == TASK_READY) {
            next = idx;
            break;
        }
    }

    if (next == -1 || next == prev) return;

    if (tasks[prev].state == TASK_RUNNING) {
        tasks[prev].state = TASK_READY;
    }
    tasks[next].state = TASK_RUNNING;
    current_task = next;

    task_switch(&tasks[prev].esp, tasks[next].esp, tasks[next].cr3, tasks[next].kstack_top);
}

int task_spawn_elf(const unsigned char *image, unsigned int image_size, int ring, int wait)
{
    if (ring != 3) return -1;
    asm volatile("cli");

    int slot = -1;
    for (int i = 1; i < MAX_TASKS; i++) {
        if (tasks[i].state == TASK_UNUSED) {
            slot = i;
            break;
        }
    }
    if (slot == -1) {
        print_text("[spawn] FAIL: no free task slots\n");
        task_dump_debug("no_slot");
        asm volatile("sti");
        return -1;
    }

    uint32_t target_cr3 = paging_create_user_directory();
    if (!target_cr3) {
        print_text("[spawn] FAIL: paging_create_user_directory returned 0\n");
        asm volatile("sti");
        return -1;
    }

    uint8_t *kstack = kmalloc(KSTACK_SIZE + 16u);
    if (!kstack) { paging_free_user_directory(target_cr3); asm volatile("sti"); return -1; }
    task_kstacks[slot] = kstack;
    uint32_t kstack_top = ((uint32_t)kstack + KSTACK_SIZE + 16u) & ~0xFu;

    unsigned int entry = 0;
    int ok = elf32_load_dir(target_cr3, image, image_size, &entry);

    if (!ok) {
        print_text("[spawn] FAIL: elf32_load_dir returned 0\n");
        paging_free_user_directory(target_cr3);
        kfree(task_kstacks[slot]); task_kstacks[slot] = 0;
        asm volatile("sti");
        return -1;
    }

    for (uint32_t sp_page = 0xBFFEC000u; sp_page < 0xBFFF0000u; sp_page += 0x1000u) {
        if (!paging_map_user_page(target_cr3, sp_page)) {
            print_text("[spawn] FAIL: stack map failed at "); print_hex(sp_page); print_text("\n");
            paging_free_user_directory(target_cr3);
            kfree(task_kstacks[slot]); task_kstacks[slot] = 0;
            asm volatile("sti");
            return -1;
        }
    }

    for (uint32_t heap_page = 0x20000000u; heap_page < 0x20800000u; heap_page += 0x1000u) {
        if (!paging_map_user_page(target_cr3, heap_page)) {
            print_text("[spawn] FAIL: heap map failed at "); print_hex(heap_page); print_text("\n");
            paging_free_user_directory(target_cr3);
            kfree(task_kstacks[slot]); task_kstacks[slot] = 0;
            asm volatile("sti");
            return -1;
        }
    }

    uint32_t *sp = (uint32_t *)kstack_top;

    if (ring == 0) {
        *(--sp) = (uint32_t)task_ring0_trampoline;
    } else {
        *(--sp) = (uint32_t)task_ring3_trampoline;
    }
    *(--sp) = 0;
    *(--sp) = 0;
    *(--sp) = 0;
    *(--sp) = 0;

    int pid = next_pid++;
    tasks[slot].pid = pid;
    tasks[slot].ppid = tasks[current_task].pid;
    tasks[slot].ring = ring;
    tasks[slot].state = TASK_READY;
    tasks[slot].exit_code = 0;
    tasks[slot].esp = (uint32_t)sp;
    tasks[slot].kstack_top = kstack_top;
    tasks[slot].cr3 = target_cr3;
    tasks[slot].entry = entry;
    tasks[slot].user_stack = 0xBFFF0000;
    tasks[slot].waiting_for_pid = -1;

	if (TASK_DEBUG == 1) {
	    task_dump_debug("before_switch");
	}

    if (wait) {
        tasks[current_task].state = TASK_BLOCKED;
        tasks[current_task].waiting_for_pid = pid;
        task_schedule();
    }

    asm volatile("sti");
    return pid;
}

void task_exit(int code)
{
    asm volatile("cli");

    int me = current_task;
    if (!me || me == network_slot) { asm volatile("sti"); return; }
#ifdef TOUR_SOCKET_PREVIEW
    asm volatile("sti");
    tour_user_net_cleanup(tasks[me].pid);
    asm volatile("cli");
#endif
    int my_pid = tasks[me].pid;
    int parent_pid = tasks[me].ppid;
    uint32_t my_cr3 = tasks[me].cr3;

    for (int i = 0; i < MAX_TASKS; i++) {
        if (tasks[i].state == TASK_BLOCKED &&
            tasks[i].pid == parent_pid &&
            tasks[i].waiting_for_pid == my_pid) {
            tasks[i].waiting_for_pid = -1;
            tasks[i].last_child_exit = code;
            tasks[i].state = TASK_READY;
        }
    }

    asm volatile("mov %0, %%cr3" :: "r"(paging_get_kernel_directory()) : "memory");
    paging_free_user_directory(my_cr3);

    tasks[me].exit_code = code;
    tasks[me].cr3 = 0;
    tasks[me].state = TASK_ZOMBIE;

    task_schedule();

    while (1) {
        asm volatile("sti; hlt");
    }
}

/* Kernel work is cooperative, user-mode tasks are preemptible. The networking
 * service is scheduled while a user app runs, never from an IRQ callback. */
static void network_service_entry(void)
{
    for (;;) {
        asm volatile("sti" ::: "memory");
        network_poll();
        asm volatile("cli" ::: "memory");
        task_schedule();
    }
}
void task_start_network_service(void)
{
    if (network_slot >= 0) return;
    for (int i = 1; i < MAX_TASKS; i++) {
        if (tasks[i].state != TASK_UNUSED) continue;
        void *stack = kmalloc(KSTACK_SIZE + 16u);
        if (!stack) return;
        task_kstacks[i] = stack;
        uint32_t top = ((uint32_t)stack + KSTACK_SIZE + 16u) & ~0xFu;
        uint32_t *sp = (uint32_t *)top;
        *(--sp) = (uint32_t)network_service_entry;
        *(--sp) = 0; *(--sp) = 0; *(--sp) = 0; *(--sp) = 0;
        tasks[i].pid = next_pid++;
        tasks[i].ring = 0;
        tasks[i].state = TASK_READY;
        tasks[i].cr3 = paging_get_kernel_directory();
        tasks[i].esp = (uint32_t)sp;
        tasks[i].kstack_top = top;
        network_slot = i;
        return;
    }
}
void task_yield(void)
{
    unsigned int f;
    asm volatile("pushfl; popl %0; cli" : "=r"(f) :: "memory");
    task_schedule();
    if (f & 0x200u) asm volatile("sti" ::: "memory");
}

#include "../tests/user_test_images.h"
void tour_user_network_test(void)
{
    print_text("Starting ring 3 protection probe (one user fault expected)\n");
    if(task_spawn_elf(user_fault_test_image,sizeof(user_fault_test_image),3,1)<0) {print_text("Protection probe failed to start\n");return;}
    if(tasks[current_task].last_child_exit!=142) {print_text("Protection probe FAIL: expected page fault 14\n");return;}
    print_text("Supervisor memory isolation PASS. Starting socket test.\n");
    if(task_spawn_elf(user_net_test_image,sizeof(user_net_test_image),3,1)<0)print_text("Socket test failed to start\n");
}
