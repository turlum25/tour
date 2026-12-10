#ifndef _TLIBC_SIGNAL_H
#define _TLIBC_SIGNAL_H
#include "sys/types.h"
typedef int sig_atomic_t;
typedef unsigned int sigset_t;
typedef void (*sighandler_t)(int);
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)
#define SIGHUP    1
#define SIGINT    2
#define SIGQUIT   3
#define SIGILL    4
#define SIGTRAP   5
#define SIGABRT   6
#define SIGFPE    8
#define SIGKILL   9
#define SIGSEGV   11
#define SIGPIPE   13
#define SIGALRM   14
#define SIGTERM   15
#define SIGCHLD   17
#define SIGCONT   18
#define SIGSTOP   19
#define SIGTSTP   20
#define SIGTTIN   21
#define SIGTTOU   22
#define NSIG      32
#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2
#define SA_RESTART  0x10000000
struct sigaction {
    sighandler_t sa_handler;
    sigset_t     sa_mask;
    int          sa_flags;
};
static inline sighandler_t signal(int sig, sighandler_t h) { (void)sig; (void)h; return SIG_DFL; }
static inline int raise(int sig) { (void)sig; return 0; }
static inline int kill(pid_t pid, int sig) { (void)pid; (void)sig; return 0; }
static inline int killpg(pid_t pgrp, int sig) { (void)pgrp; (void)sig; return 0; }
static inline int sigemptyset(sigset_t *s) { if (s) *s = 0; return 0; }
static inline int sigfillset(sigset_t *s) { if (s) *s = ~0U; return 0; }
static inline int sigaddset(sigset_t *s, int sig) { if (s) *s |= (1U << (sig & 31)); return 0; }
static inline int sigdelset(sigset_t *s, int sig) { if (s) *s &= ~(1U << (sig & 31)); return 0; }
static inline int sigismember(const sigset_t *s, int sig) { return s ? ((*s & (1U << (sig & 31))) != 0) : 0; }
static inline int sigprocmask(int how, const sigset_t *set, sigset_t *old) { (void)how;(void)set; if (old) *old = 0; return 0; }
static inline int sigaction(int sig, const struct sigaction *act, struct sigaction *old) { (void)sig;(void)act; if (old) old->sa_handler = SIG_DFL; return 0; }
static inline int sigsuspend(const sigset_t *mask) { (void)mask; return -1; }
#endif
