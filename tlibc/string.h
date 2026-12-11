#ifndef _TLIBC_STRING_H
#define _TLIBC_STRING_H

typedef unsigned int  size_t;
typedef unsigned char uint8_t;

#define NULL ((void *)0)

static char *_strtok_cursor = NULL;

static inline void *memcpy(void *destination, const void *source, size_t count) {
    uint8_t *out = (uint8_t *)destination;
    const uint8_t *in = (const uint8_t *)source;
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
    return destination;
}

static inline void *memmove(void *destination, const void *source, size_t count) {
    uint8_t *out = (uint8_t *)destination;
    const uint8_t *in = (const uint8_t *)source;
    if (out < in) {
        for (size_t i = 0; i < count; ++i) out[i] = in[i];
    } else if (out > in) {
        for (size_t i = count; i > 0; --i) out[i - 1] = in[i - 1];
    }
    return destination;
}

static inline void *memset(void *destination, int value, size_t count) {
    uint8_t *out = (uint8_t *)destination;
    for (size_t i = 0; i < count; ++i) out[i] = (uint8_t)value;
    return destination;
}

static inline int memcmp(const void *left, const void *right, size_t count) {
    const uint8_t *a = (const uint8_t *)left;
    const uint8_t *b = (const uint8_t *)right;
    for (size_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) return a[i] - b[i];
    }
    return 0;
}

static inline size_t strlen(const char *text) {
    size_t length = 0;
    while (text[length] != '\0') ++length;
    return length;
}

static inline int strcmp(const char *left, const char *right) {
    while (*left != '\0' && *left == *right) { ++left; ++right; }
    return (uint8_t)*left - (uint8_t)*right;
}

static inline int strncmp(const char *left, const char *right, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (left[i] != right[i] || left[i] == '\0') return (uint8_t)left[i] - (uint8_t)right[i];
    }
    return 0;
}

static inline char *strcpy(char *destination, const char *source) {
    char *start = destination;
    while ((*destination++ = *source++) != '\0');
    return start;
}

static inline char *strncpy(char *destination, const char *source, size_t count) {
    size_t i = 0;
    while (i < count && source[i] != '\0') { destination[i] = source[i]; ++i; }
    while (i < count) destination[i++] = '\0';
    return destination;
}

static inline char *strcat(char *destination, const char *source) {
    char *start = destination;
    while (*destination != '\0') ++destination;
    while ((*destination++ = *source++) != '\0');
    return start;
}

static inline char *strchr(const char *text, int ch) {
    while (*text != '\0') {
        if (*text == (char)ch) return (char *)text;
        ++text;
    }
    return ch == '\0' ? (char *)text : NULL;
}

static inline char *strstr(const char *haystack, const char *needle) {
    if (*needle == '\0') return (char *)haystack;
    for (; *haystack != '\0'; ++haystack) {
        const char *h = haystack, *n = needle;
        while (*h != '\0' && *n != '\0' && *h == *n) { ++h; ++n; }
        if (*n == '\0') return (char *)haystack;
    }
    return NULL;
}

static inline char *strtok(char *text, const char *delimiters) {
    if (text != NULL) _strtok_cursor = text;
    if (_strtok_cursor == NULL) return NULL;

    while (*_strtok_cursor != '\0') {
        int is_delimiter = 0;
        for (const char *d = delimiters; *d != '\0'; ++d) {
            if (*_strtok_cursor == *d) { is_delimiter = 1; break; }
        }
        if (!is_delimiter) break;
        ++_strtok_cursor;
    }

    if (*_strtok_cursor == '\0') { _strtok_cursor = NULL; return NULL; }

    char *token = _strtok_cursor;
    while (*_strtok_cursor != '\0') {
        for (const char *d = delimiters; *d != '\0'; ++d) {
            if (*_strtok_cursor == *d) { *_strtok_cursor++ = '\0'; return token; }
        }
        ++_strtok_cursor;
    }
    _strtok_cursor = NULL;
    return token;
}

static inline void *malloc(size_t size);

static inline char *strdup(const char *s) {
    if (!s) return (char *)0;
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (copy) memcpy(copy, s, len);
    return copy;
}



static inline char *strrchr(const char *s, int c) {
    const char *last = (const char *)0;
    while (*s != 0) {
        if (*s == (char)c) last = s;
        s++;
    }
    if ((char)c == 0) return (char *)s;
    return (char *)last;
}
#endif
