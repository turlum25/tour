#ifndef _TLIBC_LOCALE_H
#define _TLIBC_LOCALE_H
#define LC_ALL 0
#define LC_CTYPE 1
#define LC_MESSAGES 2
static inline char *setlocale(int c, const char *l) { (void)c; (void)l; return "C"; }
#endif
