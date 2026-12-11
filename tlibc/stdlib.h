#ifndef _TLIBC_STDLIB_H
#define _TLIBC_STDLIB_H

#include "stddef.h"
#include "stdint.h"
#include "string.h"

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     0x7FFFFFFF

typedef struct {
    int quot;
    int rem;
} div_t;

typedef struct {
    long quot;
    long rem;
} ldiv_t;

typedef struct _tlibc_blk {
    size_t size;
    int free;
    struct _tlibc_blk *next;
} _tlibc_blk_t;

#define _TLIBC_HEAP_PTR ((_tlibc_blk_t **)0x00FFF000u)
#define _TLIBC_BRK_PTR  ((uintptr_t *)0x00FFF004u)
#define _TLIBC_END_ADDR 0x04000000u


static inline void *malloc(size_t size) {
    if (size == 0) return NULL;
    if (*_TLIBC_BRK_PTR == 0) *_TLIBC_BRK_PTR = 0x01000000u;
    size = (size + 7u) & ~7u;
    _tlibc_blk_t *cur = (*_TLIBC_HEAP_PTR);
    _tlibc_blk_t *last = NULL;
    while (cur) {
        if (cur->free && cur->size >= size) {
            if (cur->size >= size + sizeof(_tlibc_blk_t) + 16) {
                _tlibc_blk_t *rem = (_tlibc_blk_t *)((uint8_t *)cur + sizeof(_tlibc_blk_t) + size);
                rem->size = cur->size - size - sizeof(_tlibc_blk_t);
                rem->free = 1;
                rem->next = cur->next;
                cur->next = rem;
                cur->size = size;
            }
            cur->free = 0;
            return (void *)(cur + 1);
        }
        last = cur;
        cur = cur->next;
    }
    size_t total = sizeof(_tlibc_blk_t) + size;
    if ((*_TLIBC_BRK_PTR) + total > _TLIBC_END_ADDR) return NULL;
    _tlibc_blk_t *blk = (_tlibc_blk_t *)(*_TLIBC_BRK_PTR);
    (*_TLIBC_BRK_PTR) += total;
    blk->size = size;
    blk->free = 0;
    blk->next = NULL;
    if (last) last->next = blk;
    else (*_TLIBC_HEAP_PTR) = blk;
    return (void *)(blk + 1);
}

static inline void free(void *ptr) {
    if (!ptr) return;
    _tlibc_blk_t *blk = (_tlibc_blk_t *)ptr - 1;
    blk->free = 1;
    _tlibc_blk_t *cur = (*_TLIBC_HEAP_PTR);
    while (cur && cur->next) {
        if (cur->free && cur->next->free &&
            (uint8_t *)cur + sizeof(_tlibc_blk_t) + cur->size == (uint8_t *)cur->next) {
            cur->size += sizeof(_tlibc_blk_t) + cur->next->size;
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}


static inline void *calloc(size_t nmemb, size_t size) {
    size_t total = nmemb * size;
    void *p = malloc(total);
    if (p) memset(p, 0, total);
    return p;
}

static inline void *realloc(void *ptr, size_t size) {
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }
    _tlibc_blk_t *blk = (_tlibc_blk_t *)ptr - 1;
    if (blk->size >= size) return ptr;
    void *np = malloc(size);
    if (np) {
        memcpy(np, ptr, blk->size);
        free(ptr);
    }
    return np;
}

static inline void exit(int status) {
    __asm__ volatile ("mov $5, %%eax; int $0x80" : : "b"(status) : "memory");
    while (1);
}

static inline void _Exit(int status) {
    exit(status);
}

static inline void abort(void) {
    exit(134);
}

static inline int atexit(void (*func)(void)) {
    (void)func;
    return 0;
}

static inline int abs(int j) { return j < 0 ? -j : j; }
static inline long labs(long j) { return j < 0 ? -j : j; }

static inline div_t div(int num, int denom) {
    div_t r = { num / denom, num % denom };
    return r;
}

static inline ldiv_t ldiv(long num, long denom) {
    ldiv_t r = { num / denom, num % denom };
    return r;
}

static inline long strtol(const char *nptr, char **endptr, int base) {
    if (!nptr) { if (endptr) *endptr = (char *)0; return 0; }
    const char *s = nptr;
    long acc = 0;
    int neg = 0;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2; base = 16;
    } else if (base == 0) {
        base = (*s == '0') ? 8 : 10;
    }
    while (*s) {
        int d = -1;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'z') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'Z') d = *s - 'A' + 10;
        if (d < 0 || d >= base) break;
        acc = acc * base + d;
        s++;
    }
    if (endptr) *endptr = (char *)s;
    return neg ? -acc : acc;
}

static inline unsigned long strtoul(const char *nptr, char **endptr, int base) {
    return (unsigned long)strtol(nptr, endptr, base);
}

static inline long long strtoll(const char *nptr, char **endptr, int base) {
    return (long long)strtol(nptr, endptr, base);
}

static inline unsigned long long strtoull(const char *nptr, char **endptr, int base) {
    return (unsigned long long)strtol(nptr, endptr, base);
}

static inline int atoi(const char *nptr) { return (int)strtol(nptr, NULL, 10); }
static inline long atol(const char *nptr) { return strtol(nptr, NULL, 10); }
static inline long long atoll(const char *nptr) { return strtoll(nptr, NULL, 10); }

static char _tlibc_env_store[32][128];
static char *_tlibc_environ[33] = {
    "PATH=/nvme:/sata",
    "HOME=/nvme",
    "PWD=/nvme",
    "PS1=$ ",
    NULL
};
static int _tlibc_env_init = 0;

static inline void _tlibc_ensure_env(void) {
    if (_tlibc_env_init) return;
    _tlibc_env_init = 1;
    for (int i = 0; i < 4; i++) {
        strcpy(_tlibc_env_store[i], _tlibc_environ[i]);
        _tlibc_environ[i] = _tlibc_env_store[i];
    }
}

static inline char *getenv(const char *name) {
    _tlibc_ensure_env();
    size_t len = strlen(name);
    for (int i = 0; _tlibc_environ[i]; i++) {
        if (strncmp(_tlibc_environ[i], name, len) == 0 && _tlibc_environ[i][len] == '=') {
            return _tlibc_environ[i] + len + 1;
        }
    }
    return NULL;
}

static inline int setenv(const char *name, const char *value, int overwrite) {
    _tlibc_ensure_env();
    size_t len = strlen(name);
    for (int i = 0; _tlibc_environ[i]; i++) {
        if (strncmp(_tlibc_environ[i], name, len) == 0 && _tlibc_environ[i][len] == '=') {
            if (!overwrite) return 0;
            strcpy(_tlibc_env_store[i], name);
            _tlibc_env_store[i][len] = '=';
            strcpy(_tlibc_env_store[i] + len + 1, value);
            return 0;
        }
    }
    for (int i = 0; i < 32; i++) {
        if (!_tlibc_environ[i]) {
            strcpy(_tlibc_env_store[i], name);
            _tlibc_env_store[i][len] = '=';
            strcpy(_tlibc_env_store[i] + len + 1, value);
            _tlibc_environ[i] = _tlibc_env_store[i];
            _tlibc_environ[i + 1] = NULL;
            return 0;
        }
    }
    return -1;
}

static inline int unsetenv(const char *name) {
    _tlibc_ensure_env();
    size_t len = strlen(name);
    for (int i = 0; _tlibc_environ[i]; i++) {
        if (strncmp(_tlibc_environ[i], name, len) == 0 && _tlibc_environ[i][len] == '=') {
            for (int j = i; _tlibc_environ[j]; j++) {
                _tlibc_environ[j] = _tlibc_environ[j + 1];
            }
            return 0;
        }
    }
    return 0;
}

static inline int putenv(char *string) {
    char *eq = strchr(string, '=');
    if (!eq) return -1;
    char key[64];
    size_t klen = (size_t)(eq - string);
    if (klen >= sizeof(key)) klen = sizeof(key) - 1;
    memcpy(key, string, klen);
    key[klen] = '\0';
    return setenv(key, eq + 1, 1);
}

static inline void qsort(void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    uint8_t *b = (uint8_t *)base;
    for (size_t i = 1; i < nmemb; i++) {
        for (size_t j = i; j > 0 && compar(b + (j - 1) * size, b + j * size) > 0; j--) {
            for (size_t k = 0; k < size; k++) {
                uint8_t t = b[(j - 1) * size + k];
                b[(j - 1) * size + k] = b[j * size + k];
                b[j * size + k] = t;
            }
        }
    }
}

static inline void *bsearch(const void *key, const void *base, size_t nmemb, size_t size, int (*compar)(const void *, const void *)) {
    const uint8_t *b = (const uint8_t *)base;
    size_t lo = 0, hi = nmemb;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int cmp = compar(key, b + mid * size);
        if (cmp == 0) return (void *)(b + mid * size);
        if (cmp < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

static unsigned int _tlibc_seed = 1;
static inline void srand(unsigned int seed) { _tlibc_seed = seed; }
static inline int rand(void) {
    _tlibc_seed = _tlibc_seed * 1103515245u + 12345u;
    return (int)((_tlibc_seed >> 1) & RAND_MAX);
}

static const char *_tlibc_progname = "prog";
static inline void setprogname(const char *p) { if (p) _tlibc_progname = p; }
static inline const char *getprogname(void) { return _tlibc_progname; }

static inline int system(const char *command) {
    (void)command;
    return -1;
}

static inline double atof(const char *nptr) {
    if (!nptr) return 0.0;
    const char *s = nptr;
    double sign = 1.0, val = 0.0, power = 1.0;
    while (*s == 32 || *s == 9 || *s == 10 || *s == 13) s++;
    if (*s == 45) { sign = -1.0; s++; }
    else if (*s == 43) { s++; }
    while (*s >= 48 && *s <= 57) {
        val = val * 10.0 + (*s - 48);
        s++;
    }
    if (*s == 46) {
        s++;
        while (*s >= 48 && *s <= 57) {
            val = val * 10.0 + (*s - 48);
            power *= 10.0;
            s++;
        }
    }
    return sign * val / power;
}
#endif
