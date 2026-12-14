#ifndef TOUR_CURL_STDLIB_H
#define TOUR_CURL_STDLIB_H
#include "kernel.h"
int atoi(const char *);
long long strtoll(const char *,char **,int);
char *tour_curl_getenv(const char *);
#define getenv tour_curl_getenv
#endif
