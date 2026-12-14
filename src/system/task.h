#ifndef TASK_H
#define TASK_H

#include "../headers/stdint.h"

#define MAX_TASKS 16
#define KSTACK_SIZE 32768

#define TASK_UNUSED  0
#define TASK_READY   1
#define TASK_RUNNING 2
#define TASK_BLOCKED 3
#define TASK_ZOMBIE  4

typedef struct {
    int pid;
    int ppid;
    int state;
    int exit_code;
    int ring;
    uint32_t esp;
    uint32_t kstack_top;
    uint32_t cr3;
    uint32_t entry;
    uint32_t user_stack;
    int waiting_for_pid;
    int last_child_exit;
} task_t;

void task_init(void);
void task_start_network_service(void);
void task_yield(void);
void task_schedule(void);
int  task_spawn_elf(const unsigned char *image, unsigned int image_size, int ring, int wait);
void task_exit(int code);
int  task_current_pid(void);

#endif
