#ifndef _TLIBC_TERMIOS_H
#define _TLIBC_TERMIOS_H
typedef unsigned int tcflag_t; typedef unsigned char cc_t;
struct termios { tcflag_t c_iflag, c_oflag, c_cflag, c_lflag; cc_t c_cc[20]; };
#define TCSANOW 0
static inline int tcgetattr(int f, struct termios *t) { (void)f; (void)t; return -1; }
static inline int tcsetattr(int f, int a, const struct termios *t) { (void)f; (void)a; (void)t; return -1; }
#endif
