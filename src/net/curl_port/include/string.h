#ifndef TOUR_CURL_STRING_H
#define TOUR_CURL_STRING_H
#include "kernel.h"
char *strchr(const char *,int);
char *strstr(const char *,const char *);
size_t strnlen(const char *,size_t);
char *tour_curl_strrchr(const char *,int);
char *tour_curl_strdup(const char *);
char *tour_curl_strerror(int);
void *memchr(const void *,int,size_t);
size_t strspn(const char *,const char *);
size_t strcspn(const char *,const char *);
char *strpbrk(const char *,const char *);
#define strrchr tour_curl_strrchr
#define strdup tour_curl_strdup
#define strerror tour_curl_strerror
#endif
