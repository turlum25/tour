#ifndef _TLIBC_SETJMP_H
#define _TLIBC_SETJMP_H
typedef unsigned int jmp_buf[6];
typedef jmp_buf sigjmp_buf;
#define sigsetjmp(env, savesigs) setjmp(env)
#define siglongjmp(env, val)     longjmp(env, val)
static inline __attribute__((returns_twice)) int setjmp(jmp_buf env) {
    int ret;
    asm volatile (
        "movl %%ebx, 0(%1)\n\t"
        "movl %%esi, 4(%1)\n\t"
        "movl %%edi, 8(%1)\n\t"
        "movl %%ebp, 12(%1)\n\t"
        "movl %%esp, 16(%1)\n\t"
        "movl $1f, 20(%1)\n\t"
        "xorl %%eax, %%eax\n\t"
        "1:"
        : "=&a"(ret), "+c"(env)
        :
        : "memory", "edx"
    );
    return ret;
}
static inline void longjmp(jmp_buf env, int val) {
    if (val == 0) val = 1;
    asm volatile (
        "movl 0(%0), %%ebx\n\t"
        "movl 4(%0), %%esi\n\t"
        "movl 8(%0), %%edi\n\t"
        "movl 12(%0), %%ebp\n\t"
        "movl 20(%0), %%edx\n\t"
        "movl 16(%0), %%esp\n\t"
        "jmp *%%edx"
        :
        : "c"(env), "a"(val)
        : "memory", "edx"
    );
    while (1);
}
#endif
