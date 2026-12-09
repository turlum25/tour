#ifndef _TLIBC_ERR_H
#define _TLIBC_ERR_H
#include "stdio.h"
#include "stdlib.h"
#include "stdarg.h"
#define err(eval, ...)  do { printf(__VA_ARGS__); printf("\n"); exit(eval); } while (0)
#define errx(eval, ...) do { printf(__VA_ARGS__); printf("\n"); exit(eval); } while (0)
#define warn(...)       do { printf(__VA_ARGS__); printf("\n"); } while (0)
#define warnx(...)      do { printf(__VA_ARGS__); printf("\n"); } while (0)
#endif
