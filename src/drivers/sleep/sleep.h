#ifndef SLEEP_H
#define SLEEP_H

#include "../../headers/stdint.h"
#include "../../kernel.h"

#define PIT_BASE_FREQUENCY 1193182
#define PIT_COMMAND_PORT   0x43
#define PIT_CHANNEL0_PORT  0x40

void timer_init(uint32_t frequency);
void timer_handler(void);
uint64_t get_ticks(void);

void sleep(uint32_t seconds);
void msleep(uint32_t milliseconds);

static inline void io_wait(void) {
    asm volatile("outb %%al, $0x80" : : "a"(0));
}

#endif /* SLEEP_H */