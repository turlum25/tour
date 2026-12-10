#ifndef _TLIBC_PWD_H
#define _TLIBC_PWD_H
#include "sys/types.h"
struct passwd { char *pw_name; char *pw_dir; char *pw_shell; uid_t pw_uid; gid_t pw_gid; };
static inline struct passwd *getpwnam(const char *n) { (void)n; return (void*)0; }
static inline struct passwd *getpwuid(uid_t u) { (void)u; return (void*)0; }
#endif
