#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel.h"
#include "mm/heap.h"

#define HEAP_BYTES (4u * 1024u * 1024u)
#define HEAP_MAGIC 0x48454150u
#define HEAP_ALIGNMENT 16u

typedef struct heap_block {
    uint32_t magic;
    uint32_t is_free;
    size_t size;
    struct heap_block *next;
} heap_block_t;

static uint8_t *const runtime_heap = (uint8_t *)0x00400000;

static char *strtok_cursor;

void *memcpy(void *destination, const void *source, size_t count) {
    uint8_t *out = (uint8_t *)destination;
    const uint8_t *in = (const uint8_t *)source;
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
    return destination;
}

void *memset(void *destination, int value, size_t count) {
    uint8_t *out = (uint8_t *)destination;
    for (size_t i = 0; i < count; ++i) out[i] = (uint8_t)value;
    return destination;
}

size_t strlen(const char *text) {
    size_t length = 0;
    while (text[length] != '\0') ++length;
    return length;
}

int strcmp(const char *left, const char *right) {
    while (*left != '\0' && *left == *right) {
        ++left;
        ++right;
    }
    return (uint8_t)*left - (uint8_t)*right;
}

char *strncpy(char *destination, const char *source, size_t count) {
    size_t i = 0;
    while (i < count && source[i] != '\0') {
        destination[i] = source[i];
        ++i;
    }
    while (i < count) destination[i++] = '\0';
    return destination;
}

char *strtok(char *text, const char *delimiters) {
    if (text != NULL) strtok_cursor = text;
    if (strtok_cursor == NULL) return NULL;

    while (*strtok_cursor != '\0') {
        int is_delimiter = 0;
        for (const char *delimiter = delimiters; *delimiter != '\0'; ++delimiter) {
            if (*strtok_cursor == *delimiter) {
                is_delimiter = 1;
                break;
            }
        }
        if (!is_delimiter) break;
        ++strtok_cursor;
    }

    if (*strtok_cursor == '\0') {
        strtok_cursor = NULL;
        return NULL;
    }

    char *token = strtok_cursor;
    while (*strtok_cursor != '\0') {
        for (const char *delimiter = delimiters; *delimiter != '\0'; ++delimiter) {
            if (*strtok_cursor == *delimiter) {
                *strtok_cursor++ = '\0';
                return token;
            }
        }
        ++strtok_cursor;
    }
    strtok_cursor = NULL;
    return token;
}

static heap_block_t *heap_initialize(void) {
    heap_block_t *first = (heap_block_t *)runtime_heap;
    if (first->magic != HEAP_MAGIC || first->size > HEAP_BYTES - sizeof(*first)) {
        first->magic = HEAP_MAGIC;
        first->is_free = 1;
        first->size = HEAP_BYTES - sizeof(*first);
        first->next = NULL;
    }
    return first;
}

/* void *malloc(size_t size) {
    if (size == 0 || size > HEAP_BYTES - sizeof(heap_block_t)) return NULL;
    if (size > SIZE_MAX - (HEAP_ALIGNMENT - 1u)) return NULL;
    size = (size + HEAP_ALIGNMENT - 1u) & ~(HEAP_ALIGNMENT - 1u);

    heap_block_t *block = heap_initialize();
    while (block != NULL) {
        if (block->magic != HEAP_MAGIC) return NULL;
        if (block->is_free && block->size >= size) {
            if (block->size >= size + sizeof(*block) + HEAP_ALIGNMENT) {
                heap_block_t *remainder = (heap_block_t *)((uint8_t *)(block + 1) + size);
                remainder->magic = HEAP_MAGIC;
                remainder->is_free = 1;
                remainder->size = block->size - size - sizeof(*block);
                remainder->next = block->next;
                block->next = remainder;
                block->size = size;
            }
            block->is_free = 0;
            return block + 1;
        }
        block = block->next;
    }
    return NULL;
}

void free(void *pointer) {
    if (pointer == NULL) return;
    uintptr_t address = (uintptr_t)pointer;
    uintptr_t heap_start = (uintptr_t)runtime_heap;
    uintptr_t heap_end = heap_start + HEAP_BYTES;
    if (address < heap_start + sizeof(heap_block_t) || address >= heap_end ||
        (address & (HEAP_ALIGNMENT - 1u)) != 0) {
        return;
    }

    heap_block_t *block = (heap_block_t *)pointer - 1;
    if (block->magic != HEAP_MAGIC || block->is_free) return;
    block->is_free = 1;

    heap_block_t *current = heap_initialize();
    while (current != NULL && current->next != NULL) {
        heap_block_t *next = current->next;
        if (current->is_free && next->is_free &&
            (uint8_t *)(current + 1) + current->size == (uint8_t *)next) {
            current->size += sizeof(*next) + next->size;
            current->next = next->next;
        } else {
            current = next;
        }
    }
}
*/

void *malloc(size_t size) {return kmalloc(size);}

void free(void *pointer) {kfree(pointer);}

uint32_t getuid(void) { return 0; }
uint32_t getgid(void) { return 0; }

static uint64_t divide_u64(uint64_t numerator, uint64_t denominator, uint64_t *remainder) {
    if (denominator == 0) {
        if (remainder != NULL) *remainder = numerator;
        return UINT64_MAX;
    }

    uint64_t quotient = 0;
    uint64_t partial = 0;
    for (int bit = 63; bit >= 0; --bit) {
        uint64_t carry = partial >> 63;
        partial = (partial << 1) | ((numerator >> bit) & 1u);
        if (carry || partial >= denominator) {
            partial -= denominator;
            quotient |= (uint64_t)1 << bit;
        }
    }
    if (remainder != NULL) *remainder = partial;
    return quotient;
}

uint64_t __udivdi3(uint64_t numerator, uint64_t denominator) {
    return divide_u64(numerator, denominator, NULL);
}

uint64_t __umoddi3(uint64_t numerator, uint64_t denominator) {
    uint64_t remainder;
    divide_u64(numerator, denominator, &remainder);
    return remainder;
}

int64_t __divdi3(int64_t numerator, int64_t denominator) {
    int negative = (numerator < 0) != (denominator < 0);
    uint64_t left = numerator < 0 ? 0u - (uint64_t)numerator : (uint64_t)numerator;
    uint64_t right = denominator < 0 ? 0u - (uint64_t)denominator : (uint64_t)denominator;
    uint64_t quotient = divide_u64(left, right, NULL);
    return negative ? (int64_t)(0u - quotient) : (int64_t)quotient;
}

int64_t __moddi3(int64_t numerator, int64_t denominator) {
    uint64_t left = numerator < 0 ? 0u - (uint64_t)numerator : (uint64_t)numerator;
    uint64_t right = denominator < 0 ? 0u - (uint64_t)denominator : (uint64_t)denominator;
    uint64_t remainder;
    divide_u64(left, right, &remainder);
    return numerator < 0 ? (int64_t)(0u - remainder) : (int64_t)remainder;
}

static int emit_unsigned(uint64_t value, uint32_t base, int uppercase, int width, char padding) {
    char digits[32];
    int length = 0;
    int emitted = 0;
    const char *alphabet = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
        digits[length++] = alphabet[(uint32_t)(value % base)];
        value /= base;
    } while (value != 0);
    while (width > length) {
        put_char(padding, VGA_COLOR_WHITE);
        ++emitted;
        --width;
    }
    while (length != 0) {
        put_char(digits[--length], VGA_COLOR_WHITE);
        ++emitted;
    }
    return emitted;
}

int printf(const char *format, ...) {
    va_list arguments;
    int emitted = 0;
    va_start(arguments, format);

    while (*format != '\0') {
        if (*format != '%') {
            put_char(*format++, VGA_COLOR_WHITE);
            ++emitted;
            continue;
        }
        ++format;
        if (*format == '%') {
            put_char(*format++, VGA_COLOR_WHITE);
            ++emitted;
            continue;
        }

        char padding = ' ';
        if (*format == '0') {
            padding = '0';
            ++format;
        }
        int width = 0;
        while (*format >= '0' && *format <= '9') {
            if (width < 100) width = width * 10 + (*format - '0');
            ++format;
        }

        int long_count = 0;
        int size_modifier = 0;
        while (*format == 'l') {
            ++long_count;
            ++format;
        }
        if (*format == 'z' || *format == 't' || *format == 'j') {
            size_modifier = 1;
            ++format;
        } else if (*format == 'h') {
            ++format;
            if (*format == 'h') ++format;
        }

        char conversion = *format;
        if (conversion == '\0') break;
        ++format;

        if (conversion == 's') {
            const char *text = va_arg(arguments, const char *);
            if (text == NULL) text = "(null)";
            while (*text != '\0') {
                put_char(*text++, VGA_COLOR_WHITE);
                ++emitted;
            }
        } else if (conversion == 'c') {
            put_char((char)va_arg(arguments, int), VGA_COLOR_WHITE);
            ++emitted;
        } else if (conversion == 'd' || conversion == 'i') {
            int64_t signed_value = long_count > 1
                ? va_arg(arguments, int64_t) : va_arg(arguments, int);
            uint64_t value;
            if (signed_value < 0) {
                put_char('-', VGA_COLOR_WHITE);
                ++emitted;
                value = 0u - (uint64_t)signed_value;
            } else {
                value = (uint64_t)signed_value;
            }
            emitted += emit_unsigned(value, 10, 0, width, padding);
        } else if (conversion == 'u' || conversion == 'x' || conversion == 'X' ||
                   conversion == 'o' || conversion == 'p') {
            uint64_t value;
            if (conversion == 'p') {
                value = (uintptr_t)va_arg(arguments, void *);
            } else if (long_count > 1) {
                value = va_arg(arguments, uint64_t);
            } else if (size_modifier) {
                value = va_arg(arguments, size_t);
            } else {
                value = va_arg(arguments, unsigned int);
            }
            uint32_t base = conversion == 'x' || conversion == 'X' || conversion == 'p'
                ? 16u : conversion == 'o' ? 8u : 10u;
            emitted += emit_unsigned(value, base, conversion == 'X', width, padding);
        } else {
            put_char('%', VGA_COLOR_WHITE);
            put_char(conversion, VGA_COLOR_WHITE);
            emitted += 2;
        }
    }

    va_end(arguments);
    return emitted;
}

char *strcpy(char *dst, const char *src) {
    char *ret = dst;
    while ((*dst++ = *src++) != '\0') {}
    return ret;
}

int strncmp(const char *s1, const char *s2, size_t n) {
    while (n > 0) {
        unsigned char c1 = (unsigned char)*s1++;
        unsigned char c2 = (unsigned char)*s2++;
        if (c1 != c2) return (int)c1 - (int)c2;
        if (c1 == '\0') return 0;
        n--;
    }
    return 0;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    for (size_t i = 0; i < n; i++) {
        if (p1[i] != p2[i]) return (int)p1[i] - (int)p2[i];
    }
    return 0;
}

void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s) {
        for (size_t i = 0; i < n; i++) d[i] = s[i];
    } else if (d > s) {
        for (size_t i = n; i > 0; i--) d[i - 1] = s[i - 1];
    }
    return dst;
}

void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    unsigned char *arr = (unsigned char *)base;
    unsigned char tmp[64];
    if (size > sizeof(tmp)) return;
    for (size_t i = 1; i < nmemb; i++) {
        size_t j = i;
        while (j > 0 && compar(arr + (j - 1) * size, arr + j * size) > 0) {
            for (size_t b = 0; b < size; b++) {
                tmp[b] = arr[(j - 1) * size + b];
                arr[(j - 1) * size + b] = arr[j * size + b];
                arr[j * size + b] = tmp[b];
            }
            j--;
        }
    }
}

void *calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *ptr = malloc(total);
    if (ptr != NULL) memset(ptr, 0, total);
    return ptr;
}

int isspace(int c)  { return c == ' ' || (c >= '\t' && c <= '\r'); }
int isdigit(int c)  { return c >= '0' && c <= '9'; }
int isalpha(int c)  { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isalnum(int c)  { return isalpha(c) || isdigit(c); }
int isxdigit(int c) { return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int toupper(int c)  { return (c >= 'a' && c <= 'z') ? (c - 32) : c; }
int tolower(int c)  { return (c >= 'A' && c <= 'Z') ? (c + 32) : c; }

unsigned long long strtoull(const char *nptr, char **endptr, int base) {
    const char *s = nptr;
    while (isspace((unsigned char)*s)) s++;
    if (*s == '+') s++;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2; base = 16;
    } else if (base == 0) {
        base = (s[0] == '0') ? 8 : 10;
    }
    unsigned long long acc = 0;
    while (*s) {
        int d;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'z') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'Z') d = *s - 'A' + 10;
        else break;
        if (d >= base) break;
        acc = acc * (unsigned long long)base + (unsigned long long)d;
        s++;
    }
    if (endptr) *endptr = (char *)s;
    return acc;
}

unsigned long strtoul(const char *nptr, char **endptr, int base) {
    return (unsigned long)strtoull(nptr, endptr, base);
}

long strtol(const char *nptr, char **endptr, int base) {
    const char *s = nptr;
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    unsigned long val = strtoul(s, endptr, base);
    return neg ? -(long)val : (long)val;
}

double strtod(const char *nptr, char **endptr) {
    const char *s = nptr;
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }

    double val = 0.0;
    while (isdigit((unsigned char)*s)) val = val * 10.0 + (*s++ - '0');
    if (*s == '.') {
        s++;
        double factor = 0.1;
        while (isdigit((unsigned char)*s)) {
            val += (*s++ - '0') * factor;
            factor *= 0.1;
        }
    }
    if (*s == 'e' || *s == 'E') {
        s++;
        int exp_neg = 0;
        if (*s == '-') { exp_neg = 1; s++; }
        else if (*s == '+') { s++; }
        int exp = 0;
        while (isdigit((unsigned char)*s)) exp = exp * 10 + (*s++ - '0');
        double p10 = 1.0;
        while (exp-- > 0) p10 *= 10.0;
        val = exp_neg ? (val / p10) : (val * p10);
    }
    if (endptr) *endptr = (char *)s;
    return neg ? -val : val;
}

float strtof(const char *nptr, char **endptr) {
    return (float)strtod(nptr, endptr);
}

static void out_ch(char *buf, size_t size, size_t *pos, char c) {
    if (*pos + 1 < size) buf[*pos] = c;
    (*pos)++;
}

int vsnprintf(char *str, size_t size, const char *format, va_list ap) {
    size_t pos = 0;
    while (*format) {
        if (*format != '%') { out_ch(str, size, &pos, *format++); continue; }
        format++;
        if (*format == '%') { out_ch(str, size, &pos, *format++); continue; }
        while (*format == '0' || *format == '-' || *format == '+' || *format == ' ' || *format == '#') format++;
        while (isdigit((unsigned char)*format)) format++;
        if (*format == '.') { format++; while (isdigit((unsigned char)*format)) format++; }
        int is_long = 0;
        while (*format == 'l' || *format == 'z') { is_long++; format++; }

        char conv = *format++;
        if (!conv) break;

        if (conv == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s) out_ch(str, size, &pos, *s++);
        } else if (conv == 'c') {
            out_ch(str, size, &pos, (char)va_arg(ap, int));
        } else if (conv == 'd' || conv == 'i') {
            long long v = (is_long > 1) ? va_arg(ap, long long) : is_long ? va_arg(ap, long) : va_arg(ap, int);
            if (v < 0) { out_ch(str, size, &pos, '-'); v = -v; }
            char tmp[24]; int i = 0;
            unsigned long long uv = (unsigned long long)v;
            do { tmp[i++] = '0' + (uv % 10); uv /= 10; } while (uv);
            while (i--) out_ch(str, size, &pos, tmp[i]);
        } else if (conv == 'u' || conv == 'x' || conv == 'X' || conv == 'p') {
            unsigned long long uv = (conv == 'p') ? (uintptr_t)va_arg(ap, void *)
                                  : (is_long > 1) ? va_arg(ap, unsigned long long)
                                  : is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
            unsigned int base = (conv == 'u') ? 10 : 16;
            const char *digits = (conv == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";
            char tmp[24]; int i = 0;
            do { tmp[i++] = digits[uv % base]; uv /= base; } while (uv);
            while (i--) out_ch(str, size, &pos, tmp[i]);
        } else if (conv == 'f' || conv == 'g' || conv == 'G') {
            double f = va_arg(ap, double);
            if (f < 0) { out_ch(str, size, &pos, '-'); f = -f; }
            long long ip = (long long)f;
            double fp = f - (double)ip;
            char tmp[24]; int i = 0;
            do { tmp[i++] = '0' + (ip % 10); ip /= 10; } while (ip);
            while (i--) out_ch(str, size, &pos, tmp[i]);
            out_ch(str, size, &pos, '.');
            for (int d = 0; d < 4; d++) {
                fp *= 10.0;
                int digit = (int)fp;
                out_ch(str, size, &pos, '0' + digit);
                fp -= digit;
            }
        }
    }
    if (size > 0) str[pos < size ? pos : size - 1] = '\0';
    return (int)pos;
}

int snprintf(char *str, size_t size, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsnprintf(str, size, format, ap);
    va_end(ap);
    return r;
}

int sprintf(char *str, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = vsnprintf(str, 4096, format, ap);
    va_end(ap);
    return r;
}

double fabs(double x)  { return x < 0.0 ? -x : x; }
float  fabsf(float x)  { return x < 0.0f ? -x : x; }

double trunc(double x) { return (double)(long long)x; }
float  truncf(float x) { return (float)(long long)x; }

double floor(double x) {
    double t = trunc(x);
    return (x < t) ? (t - 1.0) : t;
}
float floorf(float x) {
    float t = truncf(x);
    return (x < t) ? (t - 1.0f) : t;
}

double ceil(double x) {
    double t = trunc(x);
    return (x > t) ? (t + 1.0) : t;
}
float ceilf(float x) {
    float t = truncf(x);
    return (x > t) ? (t + 1.0f) : t;
}

double rint(double x) {
    return (x >= 0.0) ? floor(x + 0.5) : ceil(x - 0.5);
}
float rintf(float x) {
    return (x >= 0.0f) ? floorf(x + 0.5f) : ceilf(x - 0.5f);
}

double fmod(double x, double y) {
    if (y == 0.0) return 0.0;
    return x - trunc(x / y) * y;
}
float fmodf(float x, float y) {
    if (y == 0.0f) return 0.0f;
    return x - truncf(x / y) * y;
}

double copysign(double x, double y) {
    double ax = fabs(x);
    return (y < 0.0) ? -ax : ax;
}
float copysignf(float x, float y) {
    float ax = fabsf(x);
    return (y < 0.0f) ? -ax : ax;
}

double sqrt(double x) {
    if (x <= 0.0) return 0.0;
    double g = x;
    for (int i = 0; i < 20; i++) g = 0.5 * (g + x / g);
    return g;
}
float sqrtf(float x) {
    return (float)sqrt((double)x);
}

typedef struct { int unused; } FILE;
FILE *fopen(const char *p, const char *m) { (void)p; (void)m; return NULL; }
int fclose(FILE *f) { (void)f; return 0; }
size_t fread(void *p, size_t s, size_t n, FILE *f) { (void)p; (void)s; (void)n; (void)f; return 0; }
int fseek(FILE *f, long o, int w) { (void)f; (void)o; (void)w; return -1; }
long ftell(FILE *f) { (void)f; return 0; }

__attribute__((noreturn)) void abort(void) {
    printf("abort() called!\n");
    for (;;) { asm volatile ("cli; hlt"); }
}

int remove(const char *pathname) {
    (void)pathname;
    return -1;
}

int rename(const char *oldpath, const char *newpath) {
    (void)oldpath;
    (void)newpath;
    return -1;
}

long long strtoll(const char *nptr, char **endptr, int base) {
    const char *s = nptr;
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    unsigned long long val = strtoull(s, endptr, base);
    return neg ? -(long long)val : (long long)val;
}

int errno = 0;

void *realloc(void *ptr, size_t size) {
    if (ptr == NULL) return kmalloc(size);
    if (size == 0) { kfree(ptr); return NULL; }

    unsigned int *hdr = (unsigned int *)((unsigned char *)ptr - 24);
    if (hdr[1] != 0x48454150u) {
        void *fresh = kmalloc(size);
        if (fresh) memcpy(fresh, ptr, size);
        return fresh;
    }

    unsigned int old_size = hdr[0];
    if (old_size >= size) return ptr;

    void *new_ptr = kmalloc(size);
    if (new_ptr != NULL) {
        memcpy(new_ptr, ptr, old_size);
        kfree(ptr);
    }
    return new_ptr;
}
