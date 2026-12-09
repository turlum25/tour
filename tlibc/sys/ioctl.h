#ifndef _TLIBC_SYS_IOCTL_H
#define _TLIBC_SYS_IOCTL_H
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
#define TIOCGWINSZ 0x5413
static inline int ioctl(int fd, unsigned long req, ...) { (void)fd; (void)req; return -1; }
#endif
