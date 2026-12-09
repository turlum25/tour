#ifndef _TLIBC_FCNTL_H
#define _TLIBC_FCNTL_H

#define O_RDONLY   0x0000
#define O_WRONLY   0x0001
#define O_RDWR     0x0002
#define O_CREAT    0x0040
#define O_EXCL     0x0080
#define O_TRUNC    0x0200
#define O_APPEND   0x0400
#define O_NONBLOCK 0x0800
#define O_CLOEXEC  0x80000

#define F_DUPFD    0
#define F_GETFD    1
#define F_SETFD    2
#define F_GETFL    3
#define F_SETFL    4
#define FD_CLOEXEC 1

static inline int open(const char *path, int flags, ...) {
    int mode = 0;
    if (flags & O_WRONLY) mode = 1;
    else if (flags & O_RDWR) mode = 2;
    else if (flags & O_APPEND) mode = 3;
    int fd;
    asm volatile ("mov $9, %%eax; int $0x80" : "=a"(fd) : "b"(path), "c"(mode) : "memory");
    return fd;
}

static inline int creat(const char *path, unsigned int mode) {
    (void)mode;
    return open(path, O_WRONLY | O_CREAT | O_TRUNC);
}

static inline int fcntl(int fd, int cmd, ...) {
    (void)fd;
    (void)cmd;
    return 0;
}

#endif
