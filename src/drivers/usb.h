/* SPDX-License-Identifier: MIT */
#ifndef TOUR_USB_H
#define TOUR_USB_H
#include <stdint.h>
void usb_init(void);
void usb_poll(void);
int usb_command(const char *cmd);
/* Relative mouse movement, accumulated until read, with current button mask. */
void usb_mouse_read(int32_t *dx,int32_t *dy,uint8_t *buttons);
#endif
