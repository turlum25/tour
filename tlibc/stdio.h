#ifndef STDIO_H
#define STDIO_H

typedef unsigned int size_t;
typedef unsigned int uint32_t;

#define NULL ((void *)0)
#define EOF  (-1)

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif

static char _tlibc_inbuf[256];
static int  _tlibc_inpos = 0;
static int  _tlibc_inlen = 0;

static inline int getchar(void) {
    if (_tlibc_inpos >= _tlibc_inlen) {
        __asm__ volatile ("mov $2, %%eax; int $0x80" : : "b"(_tlibc_inbuf) : "memory");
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
    __asm__ volatile ("mov $8, %%eax; int $0x80" : "=a"(ret) : "b"(drive) : "memory");
    return ret;
}

static inline int readsector(uint32_t sector, char *buf) {
    int ret;
    __asm__ volatile ("mov $6, %%eax; int $0x80" : "=a"(ret) : "b"(sector), "c"(buf) : "memory");
    return ret;
}

static inline int writesector(uint32_t sector, const char *data) {
    int ret;
    __asm__ volatile ("mov $7, %%eax; int $0x80" : "=a"(ret) : "b"(sector), "c"(data) : "memory");
    return ret;
}

static inline void _sys_print(const char *text) {
    __asm__ volatile ("mov $1, %%eax; int $0x80" : : "b"(text) : "eax", "memory");
}

static inline void _sys_input(char *buffer) {
    __asm__ volatile ("mov $2, %%eax; int $0x80" : : "b"(buffer) : "eax", "memory");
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
        int prec = -1;
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            while (*fmt >= '0' && *fmt <= '9') { prec = prec * 10 + (*fmt - '0'); fmt++; }
        }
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
                if (prec > width) { width = prec; pad = '0'; }
                _fmt_uint(out, uv, 10, 0, width, pad);
                break;
            }

            case 'u':
                if (prec > width) { width = prec; pad = '0'; }
                _fmt_uint(out, va_arg(ap, uint32_t), 10, 0, width, pad);
                break;

            case 'x':
                if (prec > width) { width = prec; pad = '0'; }
                _fmt_uint(out, va_arg(ap, uint32_t), 16, 0, width, pad);
                break;

            case 'X':
                if (prec > width) { width = prec; pad = '0'; }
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

static inline int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    _fmt_out_t out = {buf, 0, size, 0, 0};
    return _vformat(&out, fmt, ap);
}

static inline int snprintf(char *buf, size_t size, const char *fmt, ...) {
    _fmt_out_t out = {buf, 0, size, 0, 0};
    va_list ap;
    va_start(ap, fmt);
    int ret = _vformat(&out, fmt, ap);
    va_end(ap);
    return ret;
}

static inline int sprintf(char *buf, const char *fmt, ...) {
    _fmt_out_t out = {buf, 0, 0x7FFFFFFFu, 0, 0};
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
    int in_use;
    int mode;
    size_t pos;
    size_t size;
    int eof_flag;
} FILE;

static FILE _tlibc_files[8];

static FILE _tlibc_stdin_f  = {"/dev/stdin",  1, 0, 0, 0, 0};
static FILE _tlibc_stdout_f = {"/dev/stdout", 1, 1, 0, 0, 0};
static FILE _tlibc_stderr_f = {"/dev/stderr", 1, 1, 0, 0, 0};

#define stdin  (&_tlibc_stdin_f)
#define stdout (&_tlibc_stdout_f)
#define stderr (&_tlibc_stderr_f)

static inline int remove(const char *path) {
    int ret;
    __asm__ volatile ("mov $12, %%eax; int $0x80" : "=a"(ret) : "b"(path) : "memory");
    return ret;
}

static inline int rename(const char *oldpath, const char *newpath) {
    (void)oldpath;
    (void)newpath;
    return -1;
}

static inline FILE *fopen(const char *path, const char *mode) {
    if (!path || !mode) return NULL;
    int m = 0;
    if (mode[0] == 'w') m = 1;
    else if (mode[0] == 'a') m = 2;

    struct { unsigned int size; int is_dir; } st = {0, 0};
    int stat_ret = -1;
    __asm__ volatile ("mov $14, %%eax; int $0x80" : "=a"(stat_ret) : "b"(path), "c"(&st) : "memory");

    if (m == 0 && (stat_ret != 0 || st.is_dir)) {
        return NULL;
    }

    FILE *f = NULL;
    for (int i = 0; i < 8; i++) {
        if (!_tlibc_files[i].in_use) {
            f = &_tlibc_files[i];
            break;
        }
    }
    if (!f) return NULL;

    size_t i = 0;
    while (i < 255 && path[i] != '\0') { f->path[i] = path[i]; i++; }
    f->path[i] = '\0';
    f->in_use = 1;
    f->mode = m;
    f->pos = (m == 2 && stat_ret == 0) ? st.size : 0;
    f->size = (stat_ret == 0) ? st.size : 0;
    f->eof_flag = 0;
    return f;
}

static inline int fseek(FILE *stream, long offset, int whence) {
    if (!stream) return -1;
    long new_pos = (long)stream->pos;
    if (whence == SEEK_SET) new_pos = offset;
    else if (whence == SEEK_CUR) new_pos = (long)stream->pos + offset;
    else if (whence == SEEK_END) new_pos = (long)stream->size + offset;
    else return -1;
    if (new_pos < 0) new_pos = 0;
    stream->pos = (size_t)new_pos;
    stream->eof_flag = 0;
    return 0;
}

static inline long ftell(FILE *stream) {
    if (!stream) return -1L;
    return (long)stream->pos;
}

static inline size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0 || nmemb == 0) return 0;
    unsigned int total = (unsigned int)(size * nmemb);
    struct {
        const char *path;
        void *buf;
        unsigned int len;
        unsigned int offset;
    } req = { stream->path, ptr, total, (unsigned int)stream->pos };
    int ret = -1;
    __asm__ volatile ("mov $21, %%eax; int $0x80" : "=a"(ret) : "b"(&req) : "memory");
    if (ret > 0) {
        stream->pos += (size_t)ret;
        if ((unsigned int)ret < total) stream->eof_flag = 1;
        return (size_t)ret / size;
    }
    stream->eof_flag = 1;
    return 0;
}

static inline size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
    if (!ptr || !stream || size == 0 || nmemb == 0) return 0;
    unsigned int total = (unsigned int)(size * nmemb);
    if (stream == stdout || stream == stderr) {
        const char *p = (const char *)ptr;
        char chunk[128];
        size_t idx = 0;
        while (idx < total) {
            size_t n = total - idx;
            if (n > 127) n = 127;
            for (size_t j = 0; j < n; j++) chunk[j] = p[idx + j];
            chunk[n] = '\0';
            _sys_print(chunk);
            idx += n;
        }
        return nmemb;
    }
    int ret;
    __asm__ volatile ("mov $10, %%eax; int $0x80" : "=a"(ret) : "b"(stream->path), "c"(ptr), "d"(total) : "memory");
    if (ret > 0) {
        stream->pos += (size_t)ret;
        if (stream->pos > stream->size) stream->size = stream->pos;
        return (size_t)ret / size;
    }
    return 0;
}

static inline int fclose(FILE *stream) {
    if (stream && stream != stdin && stream != stdout && stream != stderr && stream->in_use) {
        stream->in_use = 0;
    }
    return 0;
}

static inline int vfprintf(FILE *stream, const char *fmt, va_list ap) {
    if (!stream || stream == stdout || stream == stderr) {
        return vprintf(fmt, ap);
    }
    char buf[512];
    int len = vsnprintf(buf, sizeof(buf), fmt, ap);
    if (len > 0) {
        size_t wlen = (size_t)len < sizeof(buf) - 1 ? (size_t)len : sizeof(buf) - 1;
        fwrite(buf, 1, wlen, stream);
    }
    return len;
}

static inline int fprintf(FILE *stream, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vfprintf(stream, fmt, ap);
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
static inline int feof(FILE *s) { return s ? s->eof_flag : 1; }


static inline int vsscanf(const char *str, const char *fmt, va_list ap) {
    const char *s = str;
    const char *f = fmt;
    int assigned = 0;
    while (*f && *s) {
        if (*f == 32 || *f == 9 || *f == 10 || *f == 13) {
            while (*s == 32 || *s == 9 || *s == 10 || *s == 13) s++;
            f++;
            continue;
        }
        if (*f != 37) {
            if (*s != *f) break;
            s++; f++; continue;
        }
        f++;
        if (*f == 37) {
            if (*s != 37) break;
            s++; f++; continue;
        }
        while (*f == 108 || *f == 104) f++;
        if (*f == 100 || *f == 105 || *f == 117 || *f == 120 || *f == 88) {
            while (*s == 32 || *s == 9 || *s == 10 || *s == 13) s++;
            int neg = 0;
            if (*s == 45) { neg = 1; s++; }
            else if (*s == 43) { s++; }
            int base = (*f == 120 || *f == 88) ? 16 : 10;
            if ((*f == 105 || base == 16) && s[0] == 48 && (s[1] == 120 || s[1] == 88)) {
                base = 16; s += 2;
            }
            unsigned long val = 0;
            int digits = 0;
            while (*s) {
                int d = -1;
                if (*s >= 48 && *s <= 57) d = *s - 48;
                else if (*s >= 97 && *s <= 102) d = *s - 97 + 10;
                else if (*s >= 65 && *s <= 70) d = *s - 65 + 10;
                if (d < 0 || d >= base) break;
                val = val * (unsigned long)base + (unsigned long)d;
                digits++; s++;
            }
            if (digits == 0) break;
            if (*f == 100 || *f == 105) *va_arg(ap, int *) = neg ? -(int)val : (int)val;
            else *va_arg(ap, unsigned int *) = (unsigned int)val;
            assigned++;
        } else if (*f == 115) {
            while (*s == 32 || *s == 9 || *s == 10 || *s == 13) s++;
            char *out = va_arg(ap, char *);
            int chars = 0;
            while (*s && *s != 32 && *s != 9 && *s != 10 && *s != 13) {
                *out++ = *s++; chars++;
            }
            if (chars == 0) break;
            *out = 0; assigned++;
        } else if (*f == 99) {
            *va_arg(ap, char *) = *s++; assigned++;
        } else { break; }
        f++;
    }
    return assigned;
}

static inline int sscanf(const char *str, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vsscanf(str, fmt, ap);
    va_end(ap);
    return ret;
}
#endif
