#include "kernel.h"
typedef struct { int unused; } FILE;
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
size_t fread(void *p, size_t s, size_t n, FILE *f);
int fseek(FILE *f, long o, int w);
long ftell(FILE *f);
