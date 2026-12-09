#ifndef _TLIBC_STRINGS_H
#define _TLIBC_STRINGS_H
#include "string.h"
static inline int strcasecmp(const char *a, const char *b) { while(*a && *b) { char ca=*a>='A'&&*a<='Z'?*a+32:*a; char cb=*b>='A'&&*b<='Z'?*b+32:*b; if(ca!=cb) return ca-cb; a++; b++; } return *a-*b; }
static inline int strncasecmp(const char *a, const char *b, size_t n) { while(n-- && *a && *b) { char ca=*a>='A'&&*a<='Z'?*a+32:*a; char cb=*b>='A'&&*b<='Z'?*b+32:*b; if(ca!=cb) return ca-cb; a++; b++; } return 0; }
#endif
