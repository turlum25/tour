#ifndef _TLIBC_UNISTD_H
#define _TLIBC_UNISTD_H
#include "stddef.h"
#include "sys/types.h"
#include "setjmp.h"
#include "string.h"
#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
static char *optarg = (char *)0;
static int optind = 1, opterr = 1, optopt = 0, optreset = 0;
static inline int getopt(int argc, char *const argv[], const char *optstring) {
    if (optreset) { optind = 1; optreset = 0; }
    if (optind >= argc || !argv[optind] || argv[optind][0] != '-' || argv[optind][1] == '\0') return -1;
    if (argv[optind][1] == '-' && argv[optind][2] == '\0') { optind++; return -1; }
    char c = argv[optind][1];
    const char *p = strchr(optstring, c);
    if (!p) { optopt = c; optind++; return '?'; }
    if (p[1] == ':') {
        if (argv[optind][2] != '\0') { optarg = &argv[optind][2]; optind++; }
        else if (optind + 1 < argc) { optarg = argv[optind + 1]; optind += 2; }
        else { optind++; return '?'; }
    } else { optind++; }
    return c;
}
static jmp_buf _tlibc_fork_buf;
static int _tlibc_fork_active = 0;
static __attribute__((noinline)) pid_t fork(void) {
    unsigned int *fp = (unsigned int *)__builtin_frame_address(0);
    unsigned int ebx_val, esi_val, edi_val;
    __asm__ volatile ("movl %%ebx, %0; movl %%esi, %1; movl %%edi, %2"
                      : "=r"(ebx_val), "=r"(esi_val), "=r"(edi_val));
    _tlibc_fork_buf[0] = ebx_val;
    _tlibc_fork_buf[1] = esi_val;
    _tlibc_fork_buf[2] = edi_val;
    _tlibc_fork_buf[3] = fp[0];
    _tlibc_fork_buf[4] = (unsigned int)(fp + 2);
    _tlibc_fork_buf[5] = fp[1];
    _tlibc_fork_active = 1;
    return 0;
}
static inline int _tlibc_try_run(const char *path) {
    struct { unsigned int size; int is_dir; } st;
    int ret = -1;
    __asm__ volatile ("mov $14, %%eax; int $0x80" : "=a"(ret) : "b"(path), "c"(&st) : "memory");
    if (ret != 0 || st.is_dir) return -1;
    __asm__ volatile ("mov $3, %%eax; int $0x80" : : "b"(path) : "memory");
    return 0;
}
static __attribute__((noinline)) int execvp(const char *file, char *const argv[]) {
    unsigned int *hdr = (unsigned int *)0xBFFFF000;
    char **out_argv = (char **)0xBFFFF010;
    char *str_pool = (char *)0xBFFFF110;
    int argc = 0, pos = 0;
    while (argv && argv[argc] && argc < 60 && pos < 3500) {
        out_argv[argc] = str_pool + pos;
        strcpy(str_pool + pos, argv[argc]);
        pos += (int)strlen(argv[argc]) + 1;
        argc++;
    }
    out_argv[argc] = (char *)0;
    hdr[0] = 0x544F5552u;
    hdr[1] = (unsigned int)argc;
    char cand[256];
    int ok = _tlibc_try_run(file);
    if (ok < 0 && file[0] != '/') {
        strcpy(cand, "/nvme/bin/"); strcat(cand, file);
        ok = _tlibc_try_run(cand);
    }
    if (ok < 0 && file[0] != '/') {
        strcpy(cand, "/nvme/bin/"); strcat(cand, file); strcat(cand, ".elf");
        ok = _tlibc_try_run(cand);
    }
    if (ok < 0 && file[0] != '/') {
        strcpy(cand, "/nvme/"); strcat(cand, file);
        ok = _tlibc_try_run(cand);
    }
    if (ok < 0) return -1;
    if (_tlibc_fork_active) { _tlibc_fork_active = 0; longjmp(_tlibc_fork_buf, 1); }
    return 0;
}
static inline int access(const char *pathname, int mode) {
    (void)mode;
    if (!pathname || !pathname[0]) return -1;
    struct { unsigned int size; int is_dir; } st;
    int ret = -1;
    __asm__ volatile ("mov $14, %%eax; int $0x80" : "=a"(ret) : "b"(pathname), "c"(&st) : "memory");
    return (ret == 0) ? 0 : -1;
}

static char _tlibc_cwd[256] = "/nvme";
static inline int chdir(const char *path) {
    if (!path || !path[0]) return -1;
    int i = 0;
    while (path[i] && i < 255) { _tlibc_cwd[i] = path[i]; i++; }
    _tlibc_cwd[i] = 0;
    return 0;
}
static inline char *getcwd(char *buf, size_t size) {
    if (!buf || size == 0) return (void *)0;
    size_t i = 0;
    while (_tlibc_cwd[i] && i + 1 < size) { buf[i] = _tlibc_cwd[i]; i++; }
    buf[i] = 0;
    return buf;
}
static inline void _exit(int status) { __asm__ volatile ("mov $5, %%eax; int $0x80" : : "b"(status) : "memory"); while (1); }
#define no_argument       0
#define required_argument 1
#define optional_argument 2
struct option { const char *name; int has_arg; int *flag; int val; };
static inline int getopt_long(int argc, char *const argv[], const char *optstring, const struct option *longopts, int *longindex) { (void)longopts; (void)longindex; return getopt(argc, argv, optstring); }
typedef unsigned int useconds_t;
static inline int usleep(useconds_t usec) {
    unsigned int ms = (usec + 999u) / 1000u;
    if (ms == 0) return 0;
    __asm__ volatile ("mov $16, %%eax; int $0x80" : : "b"(ms) : "memory");
    return 0;
}
static inline unsigned int sleep(unsigned int seconds) {
    if (seconds > 0) {
        __asm__ volatile ("mov $16, %%eax; int $0x80" : : "b"(seconds * 1000u) : "memory");
    }
    return 0;
}
static inline int timer_reinit(unsigned int frequency) {
    __asm__ volatile ("mov $17, %%eax; int $0x80" : : "b"(frequency) : "memory");
    return 0;
}
#endif
