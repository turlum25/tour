#ifndef TOUR_RTL8139_H
#define TOUR_RTL8139_H
#include <stdint.h>
int rtl8139_init(uint8_t mac[6]);
int rtl8139_send(const void *frame, unsigned length);
int rtl8139_receive(void *frame, unsigned capacity);
int rtl8139_link(void);
#endif
