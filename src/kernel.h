#ifndef KERNEL_H
#define KERNEL_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#define VGA_WIDTH        80u
#define VGA_HEIGHT       25u
#define VGA_CELLS        (VGA_WIDTH * VGA_HEIGHT)
extern int VGA_COLOR_WHITE;
#define VGA_COLOR_RED    0x0Cu
#define VGA_COLOR_GREEN  0x0Au
#define VGA_COLOR_YELLOW 0x0Eu

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ __volatile__("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ __volatile__("outb %0, %1" : : "a"(value), "Nd"(port));
}



void printcol(const char *str, uint8_t color);
void put_char(char ch, uint8_t color);
int strings_match(const char *s1, const char *s2);
int StringPrefixMatch(const char *s, const char *prefix);
void printcolvar(uint64_t data, uint8_t mode, uint8_t color);
//void DetectCPU();
//void checkprintram();
extern char CPUType[];
extern uint64_t TakenRAM;
extern uint64_t TotalRAM;
void print(const char *str);

void *memcpy(void *destination, const void *source, size_t count);
void *memset(void *destination, int value, size_t count);
void *memmove(void *dst, const void *src, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);

size_t strlen(const char *text);
int strcmp(const char *left, const char *right);
int strncmp(const char *s1, const char *s2, size_t n);
char *strcpy(char *dst, const char *src);
char *strncpy(char *destination, const char *source, size_t count);
char *strtok(char *text, const char *delimiters);
void run(const char *file);
void ring0run(const char *file);

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *));

void *malloc(size_t size);
void *calloc(size_t nmemb, size_t size);
void free(void *pointer);

uint32_t getuid(void);
uint32_t getgid(void);
int printf(const char *format, ...); // How the fuck is this here i do NOT remember making this

int isspace(int c);
int isdigit(int c);
int isalpha(int c);
int isalnum(int c);
int isxdigit(int c);
int toupper(int c);
int tolower(int c);

long               strtol(const char *nptr, char **endptr, int base);
unsigned long      strtoul(const char *nptr, char **endptr, int base);
unsigned long long strtoull(const char *nptr, char **endptr, int base);
double             strtod(const char *nptr, char **endptr);
float              strtof(const char *nptr, char **endptr);

int vsnprintf(char *str, size_t size, const char *format, va_list ap);
int snprintf(char *str, size_t size, const char *format, ...);
int sprintf(char *str, const char *format, ...);

double fabs(double x);
float  fabsf(float x);
double floor(double x);
float  floorf(float x);
double ceil(double x);
float  ceilf(float x);
double trunc(double x);
float  truncf(float x);
double rint(double x);
float  rintf(float x);
double sqrt(double x);
float  sqrtf(float x);
double fmod(double x, double y);
float  fmodf(float x, float y);
double copysign(double x, double y);
float  copysignf(float x, float y);

void *realloc(void *ptr, size_t size);
__attribute__((noreturn)) void abort(void);
int remove(const char *pathname);
int rename(const char *oldpath, const char *newpath);

long long strtoll(const char *nptr, char **endptr, int base);

void print_text(const char *t);
void print_hex(unsigned int n);
void print_uint(unsigned int n);


#endif /* KERNEL_H */
