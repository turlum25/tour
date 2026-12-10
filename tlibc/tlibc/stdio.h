#ifndef STDIO_H
#define STDIO_H

typedef unsigned int size_t;
typedef unsigned int uint32_t;

#define NULL ((void *)0)
#define EOF  (-1)

static char _tlibc_inbuf[256];
static int  _tlibc_inpos = 0;
static int  _tlibc_inlen = 0;

static inline int getchar(void) {
    if (_tlibc_inpos >= _tlibc_inlen) {
        asm volatile ("mov $2, %%eax; int $0x80" : : "b"(_tlibc_inbuf) : "memory");
        _tlibc_inlen = 0;
        while (_tlibc_inbuf[_tlibc_inlen] != '\0') _tlibc_inlen++;
        _tlibc_inbuf[_tlibc_inlen++] = '\n';
        _tlibc_inpos = 0;
    }
    return (unsigned char)_tlibc_inbuf[_tlibc_inpos++];
}


typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)

static inline uint32_t setdrive(uint32_t drive) {
    uint32_t ret;
    asm volatile ("mov $8, %%eax; int $0x80" : "=a"(ret) : "b"(drive) : "memory");
    return ret;
}

static inline int readsector(uint32_t sector, char *buf) {
    int ret;
    asm volatile ("mov $6, %%eax; int $0x80" : "=a"(ret) : "b"(sector), "c"(buf) : "memory");
    return ret;
}

static inline int writesector(uint32_t sector, const char *data) {
    int ret;
    asm volatile ("mov $7, %%eax; int $0x80" : "=a"(ret) : "b"(sector), "c"(data) : "memory");
    return ret;
}


static inline void _sys_print(const char *text) {
    asm volatile ("mov $1, %%eax; int $0x80" : : "b"(text) : "eax", "memory");
}

static inline void _sys_input(char *buffer) {
    asm volatile ("mov $2, %%eax; int $0x80" : : "b"(buffer) : "eax", "memory");
}

static inline int putchar(int c) {
    char buf[2] = {(char)c, '\0'};
    _sys_print(buf);
    return (unsigned char)c;
}

static inline int puts(const char *s) {
    _sys_print(s);
    putchar('\n');
    return 0;
}

typedef struct {
    char *buf;
    size_t pos;
    size_t cap;
    int to_screen;
    int count;
} _fmt_out_t;

static inline void _fmt_putc(_fmt_out_t *out, char c) {
    out->count++;
    if (out->to_screen) {
        out->buf[out->pos++] = c;
        if (out->pos >= out->cap - 1) {
            out->buf[out->pos] = '\0';
            _sys_print(out->buf);
            out->pos = 0;
        }
    } else if (out->buf != NULL && out->pos + 1 < out->cap) {
        out->buf[out->pos++] = c;
    }
}

static inline void _fmt_flush(_fmt_out_t *out) {
    if (out->to_screen && out->pos > 0) {
        out->buf[out->pos] = '\0';
        _sys_print(out->buf);
        out->pos = 0;
    } else if (!out->to_screen && out->buf != NULL && out->cap > 0) {
        out->buf[out->pos] = '\0';
    }
}

static inline void _fmt_uint(_fmt_out_t *out, uint32_t val, uint32_t base, int upper, int width, char pad) {
    char tmp[32];
    int len = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";

    do {
        tmp[len++] = digits[val % base];
        val /= base;
    } while (val != 0);

    while (width > len) { _fmt_putc(out, pad); width--; }
    while (len > 0) _fmt_putc(out, tmp[--len]);
}

static inline int _vformat(_fmt_out_t *out, const char *fmt, va_list ap) {
    while (*fmt != '\0') {
        if (*fmt != '%') { _fmt_putc(out, *fmt++); continue; }
        fmt++;
        if (*fmt == '%') { _fmt_putc(out, *fmt++); continue; }

        char pad = ' ';
        if (*fmt == '0') { pad = '0'; fmt++; }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }
        while (*fmt == 'l' || *fmt == 'z' || *fmt == 'h') fmt++;

        switch (*fmt) {
            case 'c':
                _fmt_putc(out, (char)va_arg(ap, int));
                break;

            case 's': {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                int len = 0;
                while (s[len]) len++;
                while (width > len) { _fmt_putc(out, ' '); width--; }
                while (*s) _fmt_putc(out, *s++);
                break;
            }

            case 'd':
            case 'i': {
                int v = va_arg(ap, int);
                uint32_t uv;
                if (v < 0) {
                    _fmt_putc(out, '-');
                    if (width > 0) width--;
                    uv = (uint32_t)(-(v + 1)) + 1u;
                } else {
                    uv = (uint32_t)v;
                }
                _fmt_uint(out, uv, 10, 0, width, pad);
                break;
            }

            case 'u':
                _fmt_uint(out, va_arg(ap, uint32_t), 10, 0, width, pad);
                break;

            case 'x':
                _fmt_uint(out, va_arg(ap, uint32_t), 16, 0, width, pad);
                break;

            case 'X':
                _fmt_uint(out, va_arg(ap, uint32_t), 16, 1, width, pad);
                break;

            case 'p':
                _fmt_putc(out, '0');
                _fmt_putc(out, 'x');
                _fmt_uint(out, (uint32_t)va_arg(ap, void *), 16, 0, 8, '0');
                break;

            default:
                _fmt_putc(out, '%');
                _fmt_putc(out, *fmt);
                break;
        }
        fmt++;
    }

    _fmt_flush(out);
    return out->count;
}

static inline int vprintf(const char *fmt, va_list ap) {
    char screen_buf[128];
    _fmt_out_t out = {screen_buf, 0, sizeof(screen_buf), 1, 0};
    return _vformat(&out, fmt, ap);
}

static inline int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vprintf(fmt, ap);
    va_end(ap);
    return ret;
}

static inline int snprintf(char *buf, size_t size, const char *fmt, ...) {
    _fmt_out_t out = {buf, 0, size, 0, 0};
    va_list ap;
    va_start(ap, fmt);
    int ret = _vformat(&out, fmt, ap);
    va_end(ap);
    return ret;
}

static inline char *gets_s(char *buf, size_t size) {
    if (!buf || size == 0) return NULL;
    _sys_input(buf);
    buf[size - 1] = '\0';
    return buf;
}

typedef struct {
    char path[256];
    int mode; // 0 = read, 1 = write, 2 = append
    size_t pos;
} FILE;

static inline int remove(const char *path) {
    int ret;
    asm volatile ("mov $12, %%eax; int $0x80" : "=a"(ret) : "b"(path) : "memory");
    return ret;
}

static inline FILE *fopen(const char *path, const char *mode) {
    if (!path || !mode) return NULL;
    static FILE _static_file;
    size_t i = 0;
    while (i < 255 && path[i] != '\0') { _static_file.path[i] = path[i]; i++; }
    _static_file.path[i] = '\0';
    _static_file.pos = 0;
    if (mode[0] == 'w') _static_file.mode = 1;
    else if (mode[0] == 'a') _static_file.mode = 2;
    else _static_file.mode = 0;
    return &_static_file;
}

static inline size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0 || nmemb == 0) return 0;
    unsigned int total = (unsigned int)(size * nmemb);
    int ret;
    asm volatile ("mov $9, %%eax; int $0x80" : "=a"(ret) : "b"(stream->path), "c"(ptr), "d"(total) : "memory");
    return ret > 0 ? (size_t)ret / size : 0;
}

static inline size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0 || nmemb == 0) return 0;
    unsigned int total = (unsigned int)(size * nmemb);
    int ret;
    asm volatile ("mov $10, %%eax; int $0x80" : "=a"(ret) : "b"(stream->path), "c"(ptr), "d"(total) : "memory");
    return ret > 0 ? (size_t)ret / size : 0;
}

static inline int fclose(FILE *stream) {
    (void)stream;
    return 0;
}


static FILE _tlibc_stdin_f  = {"/dev/stdin",  0, 0};
static FILE _tlibc_stdout_f = {"/dev/stdout", 1, 0};
static FILE _tlibc_stderr_f = {"/dev/stderr", 1, 0};

#define stdin  (&_tlibc_stdin_f)
#define stdout (&_tlibc_stdout_f)
#define stderr (&_tlibc_stderr_f)

static inline int fprintf(FILE *stream, const char *fmt, ...) {
    (void)stream;
    va_list ap;
    va_start(ap, fmt);
    int ret = vprintf(fmt, ap);
    va_end(ap);
    return ret;
}

static inline void perror(const char *s) {
    if (s && *s) {
        _sys_print(s);
        _sys_print(": error\n");
    } else {
        _sys_print("error\n");
    }
}


static inline int fflush(FILE *s) { (void)s; return 0; }
static inline int ferror(FILE *s) { (void)s; return 0; }
#endif
