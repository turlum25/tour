#ifndef _TLIBC_SYS_CDEFS_H
#define _TLIBC_SYS_CDEFS_H
#define __BEGIN_DECLS
#define __END_DECLS
#define __RCSID(s)
#define __COPYRIGHT(s)
#define __dead __attribute__((noreturn))
#define __printflike(a,b)
#define __unused __attribute__((unused))
#define __arraycount(a) (sizeof(a)/sizeof((a)[0]))
#endif
