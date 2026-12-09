#include "sleep.h"

#define PIT_MIN_FREQUENCY 19u

static volatile uint32_t ticks_lo = 0;
static volatile uint32_t ticks_hi = 0;

static uint32_t current_frequency = 100;

static inline uint32_t irq_save(void) {
    uint32_t flags;
    asm volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(uint32_t flags) {
    if (flags & 0x200) {
        asm volatile("sti" : : : "memory");
    }
}

void timer_init(uint32_t frequency) {
    if (frequency < PIT_MIN_FREQUENCY) frequency = PIT_MIN_FREQUENCY;
    if (frequency > PIT_BASE_FREQUENCY) frequency = PIT_BASE_FREQUENCY;

    uint32_t divisor = PIT_BASE_FREQUENCY / frequency;
    current_frequency = PIT_BASE_FREQUENCY / divisor;

    uint32_t flags = irq_save();
    outb(PIT_COMMAND_PORT, 0x36);
    io_wait();
    outb(PIT_CHANNEL0_PORT, (uint8_t)(divisor & 0xFF));
    io_wait();
    outb(PIT_CHANNEL0_PORT, (uint8_t)((divisor >> 8) & 0xFF));
    irq_restore(flags);
}

void timer_handler(void) {
    if (++ticks_lo == 0) {
        ticks_hi++;
    }
}

uint64_t get_ticks(void) {
    uint32_t hi, lo;
    do {
        hi = ticks_hi;
        lo = ticks_lo;
    } while (hi != ticks_hi);
    return ((uint64_t)hi << 32) | lo;
}

static uint32_t ms_to_ticks(uint32_t ms) {
    uint32_t whole = (ms / 1000u) * current_frequency;
    uint32_t part  = ((ms % 1000u) * current_frequency + 999u) / 1000u;
    return whole + part;
}

void msleep(uint32_t milliseconds) {
    if (milliseconds == 0) {
        return;
    }
    uint64_t target = get_ticks() + ms_to_ticks(milliseconds) + 1;

    uint32_t flags = irq_save();
    while (get_ticks() < target) {
        asm volatile("sti; hlt" : : : "memory");
        asm volatile("cli" : : : "memory");
    }
    irq_restore(flags);
}
