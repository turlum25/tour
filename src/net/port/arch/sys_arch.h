#ifndef TOUR_SYS_ARCH_H
#define TOUR_SYS_ARCH_H
#include <stdint.h>
typedef struct tour_sem *sys_sem_t;
typedef struct tour_mutex *sys_mutex_t;
typedef struct tour_mbox *sys_mbox_t;
typedef unsigned int sys_thread_t;
typedef uint32_t sys_prot_t;
#define SYS_SEM_NULL ((sys_sem_t)0)
#define SYS_MBOX_NULL ((sys_mbox_t)0)
#define sys_sem_valid(s) ((s) && *(s))
#define sys_sem_set_invalid(s) (*(s) = SYS_SEM_NULL)
#define sys_mutex_valid(s) ((s) && *(s))
#define sys_mutex_set_invalid(s) (*(s) = 0)
#define sys_mbox_valid(s) ((s) && *(s))
#define sys_mbox_set_invalid(s) (*(s) = SYS_MBOX_NULL)
#endif
