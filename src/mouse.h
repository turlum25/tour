#ifndef MOUSE_H
#define MOUSE_H

void mouse_init(void);
void mouse_handler(void);
int  mouse_poll(int *out_dx, int *out_dy, int *out_buttons);

#endif
