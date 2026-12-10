#ifndef _TLIBC_SYS_WAIT_H
#define _TLIBC_SYS_WAIT_H
#include "types.h"
#define WNOHANG   1
#define WUNTRACED 2
#define WIFEXITED(s)   (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) & 0xff00) >> 8)
#define WIFSIGNALED(s) (0)
#define WTERMSIG(s)    (0)
static inline pid_t waitpid(pid_t pid, int *status, int options) { (void)pid; (void)options; if (status) *status = 0; return 1; }
#endif
