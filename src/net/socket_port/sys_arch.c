/* SPDX-License-Identifier: MIT */
#include "lwip/sys.h"
#include "lwip/err.h"
#include "net/socket_port/worker.h"
#include <stdint.h>
#include <stddef.h>

#define SEM_COUNT 48
#define MUTEX_COUNT 16
#define MBOX_COUNT 24
#define MBOX_CAPACITY 32
#define WORKER_STACK 65536
struct tour_sem { unsigned used, signaled; };
struct tour_mutex { unsigned used, owner, depth; };
struct tour_mbox { unsigned used, head, tail, count, cap; void *data[MBOX_CAPACITY]; };
static struct tour_sem sems[SEM_COUNT];
static struct tour_mutex mutexes[MUTEX_COUNT];
static struct tour_mbox mboxes[MBOX_COUNT];
static unsigned worker_exists, in_worker;
static uintptr_t shell_sp, worker_sp;
static lwip_thread_fn worker_fn;
static void *worker_arg;
static unsigned char worker_stack[WORKER_STACK] __attribute__((aligned(16)));
extern void tour_fiber_switch(uintptr_t *, uintptr_t);
extern void network_poll(void);

#if defined(TOUR_SOCKET_HOST_TEST) && defined(__x86_64__)
__asm__(".text\n"
        ".globl tour_fiber_switch\n"
        "tour_fiber_switch:\n"
        "pushq %rbp\n pushq %rbx\n pushq %r12\n pushq %r13\n pushq %r14\n pushq %r15\n"
        "movq %rsp,(%rdi)\n movq %rsi,%rsp\n"
        "popq %r15\n popq %r14\n popq %r13\n popq %r12\n popq %rbx\n popq %rbp\n ret\n");
#else
__asm__(".text\n"
        ".globl tour_fiber_switch\n"
        "tour_fiber_switch:\n"
        "pushl %ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n"
        "movl 20(%esp), %eax\n movl 24(%esp), %edx\n"
        "movl %esp, (%eax)\n movl %edx, %esp\n"
        "popl %edi\n popl %esi\n popl %ebx\n popl %ebp\n ret\n");
#endif

static void worker_entry(void) {
    worker_fn(worker_arg);
    abort();
}
int tour_lwip_in_worker(void) { return (int)in_worker; }
void tour_lwip_worker_step(void) {
    if (!worker_exists || in_worker) return;
    in_worker=1;
    tour_fiber_switch(&shell_sp, worker_sp);
    in_worker=0;
}
static void wait_step(void) {
    if (in_worker) {
        in_worker=0;
        tour_fiber_switch(&worker_sp, shell_sp);
        in_worker=1;
    } else {
        network_poll();
    }
}
void sys_init(void) { }
sys_thread_t sys_thread_new(const char *name, lwip_thread_fn fn, void *arg, int size, int prio) {
    (void)name; (void)prio;
    if (worker_exists || !fn || size < 0 || size > WORKER_STACK) abort();
    worker_fn=fn; worker_arg=arg;
    uintptr_t *sp=(uintptr_t *)(worker_stack+sizeof(worker_stack));
    *--sp=0;
    *--sp=(uintptr_t)worker_entry;
    *--sp=0; *--sp=0; *--sp=0; *--sp=0;
#if defined(TOUR_SOCKET_HOST_TEST) && defined(__x86_64__)
    *--sp=0; *--sp=0;
#endif
    worker_sp=(uintptr_t)sp; worker_exists=1;
    return 1;
}
sys_prot_t sys_arch_protect(void) {
#ifdef TOUR_SOCKET_HOST_TEST
    return 0;
#else
    uint32_t f;
    __asm__ volatile("pushfl; popl %0; cli":"=r"(f)::"memory");
    return f;
#endif
}
void sys_arch_unprotect(sys_prot_t f) {
#ifdef TOUR_SOCKET_HOST_TEST
    (void)f;
#else
    if (f & 0x200) __asm__ volatile("sti" ::: "memory");
#endif
}
err_t sys_sem_new(sys_sem_t *s, u8_t count) {
    *s=0;
    for(unsigned i=0;i<SEM_COUNT;i++) if(!sems[i].used) {
        sems[i].used=1; sems[i].signaled=(count!=0); *s=&sems[i]; return ERR_OK;
    }
    return ERR_MEM;
}
void sys_sem_signal(sys_sem_t *s) { LWIP_ASSERT("sem",sys_sem_valid(s)); (*s)->signaled=1; }
void sys_sem_free(sys_sem_t *s) { LWIP_ASSERT("sem",sys_sem_valid(s)); (*s)->used=0; *s=0; }
u32_t sys_arch_sem_wait(sys_sem_t *s,u32_t timeout) {
    u32_t start=sys_now(); LWIP_ASSERT("sem",sys_sem_valid(s));
    while(!(*s)->signaled) {
        if(timeout && sys_now()-start>=timeout) return SYS_ARCH_TIMEOUT;
        wait_step();
    }
    (*s)->signaled=0; return sys_now()-start;
}
err_t sys_mutex_new(sys_mutex_t *m) {
    *m=0;
    for(unsigned i=0;i<MUTEX_COUNT;i++) if(!mutexes[i].used) {
        mutexes[i].used=1;mutexes[i].owner=0;mutexes[i].depth=0;*m=&mutexes[i];return ERR_OK;
    }
    return ERR_MEM;
}
void sys_mutex_lock(sys_mutex_t *m) {
    unsigned me=in_worker+1; LWIP_ASSERT("mutex",sys_mutex_valid(m));
    while((*m)->owner && (*m)->owner!=me) wait_step();
    (*m)->owner=me; ++(*m)->depth;
}
void sys_mutex_unlock(sys_mutex_t *m) {
    LWIP_ASSERT("mutex owner",sys_mutex_valid(m)&&(*m)->owner==in_worker+1&&(*m)->depth);
    if(!--(*m)->depth) (*m)->owner=0;
}
void sys_mutex_free(sys_mutex_t *m) {
    LWIP_ASSERT("mutex free",sys_mutex_valid(m)&&!(*m)->owner);
    (*m)->used=0; *m=0;
}
int tour_lwip_mutex_owned(sys_mutex_t *m) { return sys_mutex_valid(m)&&(*m)->owner==in_worker+1; }
err_t sys_mbox_new(sys_mbox_t *m,int size) {
    *m=0;
    if(size<=0 || size>MBOX_CAPACITY) return ERR_MEM;
    for(unsigned i=0;i<MBOX_COUNT;i++) if(!mboxes[i].used) {
        struct tour_mbox *b=&mboxes[i]; b->used=1;b->head=b->tail=b->count=0;b->cap=(unsigned)size;*m=b;return ERR_OK;
    }
    return ERR_MEM;
}
err_t sys_mbox_trypost(sys_mbox_t *m,void *msg) {
    LWIP_ASSERT("mbox",sys_mbox_valid(m)); struct tour_mbox *b=*m;
    if(b->count==b->cap) return ERR_MEM;
    b->data[b->tail]=msg;b->tail=(b->tail+1)%b->cap;++b->count;return ERR_OK;
}
err_t sys_mbox_trypost_fromisr(sys_mbox_t *m,void *msg) {
    (void)m; (void)msg; return ERR_MEM;
}
void sys_mbox_post(sys_mbox_t *m,void *msg) { while(sys_mbox_trypost(m,msg)!=ERR_OK) wait_step(); }
u32_t sys_arch_mbox_tryfetch(sys_mbox_t *m,void **msg) {
    LWIP_ASSERT("mbox",sys_mbox_valid(m)); struct tour_mbox *b=*m;
    if(!b->count) { if(msg)*msg=0;return SYS_MBOX_EMPTY; }
    if(msg)*msg=b->data[b->head];b->head=(b->head+1)%b->cap;--b->count;return 0;
}
u32_t sys_arch_mbox_fetch(sys_mbox_t *m,void **msg,u32_t timeout) {
    u32_t start=sys_now();
    while(sys_arch_mbox_tryfetch(m,msg)==SYS_MBOX_EMPTY) {
        if(timeout && sys_now()-start>=timeout) return SYS_ARCH_TIMEOUT;
        wait_step();
    }
    return sys_now()-start;
}
void sys_mbox_free(sys_mbox_t *m) { LWIP_ASSERT("mbox",sys_mbox_valid(m));(*m)->used=0;*m=0; }
