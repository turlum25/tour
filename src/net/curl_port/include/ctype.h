#ifndef TOUR_CURL_CTYPE_H
#define TOUR_CURL_CTYPE_H
#include "kernel.h"
static inline int isupper(int c){return c>='A'&&c<='Z';}
static inline int islower(int c){return c>='a'&&c<='z';}
static inline int isprint(int c){return c>=32&&c<127;}
static inline int iscntrl(int c){return c>=0&&(c<32||c==127);}
#endif
