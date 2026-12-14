#include "mouse.h"
#include "headers/stdint.h"

static inline unsigned char m_inb(unsigned short port) {
    unsigned char ret;
    asm volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void m_outb(unsigned short port, unsigned char val) {
    asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static void mouse_wait(int type) {
    unsigned int timeout = 100000;
    if (type == 0) {
        while (timeout--) {
            if (m_inb(0x64) & 1) return;
        }
    } else {
        while (timeout--) {
            if ((m_inb(0x64) & 2) == 0) return;
        }
    }
}

static void mouse_write(unsigned char data) {
    mouse_wait(1);
    m_outb(0x64, 0xD4);
    mouse_wait(1);
    m_outb(0x60, data);
}

static unsigned char mouse_read(void) {
    mouse_wait(0);
    return m_inb(0x60);
}

static volatile int acc_dx = 0;
static volatile int acc_dy = 0;
static volatile int cur_buttons = 0;
static volatile int has_event = 0;

static unsigned char packet[3];
static int cycle = 0;

void mouse_init(void) {
    mouse_wait(1);
    m_outb(0x64, 0xA8);

    mouse_wait(1);
    m_outb(0x64, 0x20);
    mouse_wait(0);
    unsigned char status = (m_inb(0x60) | 0x03) & ~0x30;
    mouse_wait(1);
    m_outb(0x64, 0x60);
    mouse_wait(1);
    m_outb(0x60, status);

    mouse_write(0xF6);
    mouse_read();

    mouse_write(0xF4);
    mouse_read();

    unsigned char m1 = m_inb(0x21) & ~(1 << 2);
    m_outb(0x21, m1);
    unsigned char m2 = m_inb(0xA1) & ~(1 << 4);
    m_outb(0xA1, m2);
}

void mouse_handler(void) {
    unsigned char status = m_inb(0x64);
    if (!(status & 0x01) || !(status & 0x20)) return;

    unsigned char data = m_inb(0x60);
    if (cycle == 0 && !(data & 0x08)) return;

    packet[cycle++] = data;
    if (cycle == 3) {
        cycle = 0;
        if ((packet[0] & 0x40) || (packet[0] & 0x80)) return;

        int dx = (int)packet[1] - ((packet[0] & 0x10) ? 256 : 0);
        int dy = (int)packet[2] - ((packet[0] & 0x20) ? 256 : 0);

        acc_dx += dx;
        acc_dy -= dy;
        cur_buttons = packet[0] & 0x07;
        has_event = 1;
    }
}

int mouse_poll(int *out_dx, int *out_dy, int *out_buttons) {
    asm volatile("cli");
    int ev = has_event;
    if (out_dx) *out_dx = acc_dx;
    if (out_dy) *out_dy = acc_dy;
    if (out_buttons) *out_buttons = cur_buttons;
    acc_dx = 0;
    acc_dy = 0;
    has_event = 0;
    asm volatile("sti");
    return ev;
}
