#ifndef TOUR_LWIP_STRING_H
#define TOUR_LWIP_STRING_H
#include "kernel.h"
char *strchr(const char *, int);
char *strstr(const char *, const char *);
size_t strnlen(const char *, size_t);
#endif
