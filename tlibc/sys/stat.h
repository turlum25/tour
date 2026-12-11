#ifndef _TLIBC_SYS_STAT_H
#define _TLIBC_SYS_STAT_H
#include "types.h"
#define S_IFMT   0170000
#define S_IFDIR  0040000
#define S_IFCHR  0020000
#define S_IFBLK  0060000
#define S_IFREG  0100000
#define S_IFIFO  0010000
#define S_IFLNK  0120000
#define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
#define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
#define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
#define S_ISBLK(m)  (((m) & S_IFMT) == S_IFBLK)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISLNK(m)  (((m) & S_IFMT) == S_IFLNK)
struct stat {
    unsigned int st_dev;
    unsigned int st_ino;
    mode_t       st_mode;
    unsigned int st_nlink;
    uid_t        st_uid;
    gid_t        st_gid;
    off_t        st_size;
    long         st_atime;
    long         st_mtime;
    long         st_ctime;
};
static inline int stat(const char *path, struct stat *buf) {
    if (!path || !path[0]) return -1;
    struct { unsigned int size; int is_dir; } st = {0, 0};
    int ret = -1;
    __asm__ volatile ("mov $14, %%eax; int $0x80" : "=a"(ret) : "b"(path), "c"(&st) : "memory");
    if (ret != 0) return -1;
    if (buf) {
        for (unsigned int i = 0; i < sizeof(*buf); i++) ((char *)buf)[i] = 0;
        buf->st_mode = st.is_dir ? (S_IFDIR | 0755) : (S_IFREG | 0755);
        buf->st_size = (off_t)st.size;
    }
    return 0;
}


static inline int lstat(const char *path, struct stat *buf) { return stat(path, buf); }
static inline int fstat(int fd, struct stat *buf) {
    (void)fd;
    if (buf) {
        for (unsigned int i = 0; i < sizeof(*buf); i++) ((char *)buf)[i] = 0;
        buf->st_mode = S_IFREG | 0755;
    }
    return 0;
}
static inline int mkdir(const char *path, mode_t mode) {
    (void)mode;
    int r = -1;
    asm volatile ("mov $12, %%eax; int $0x80" : "=a"(r) : "b"(path) : "memory");
    return r;
}
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 0070
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IRWXO 0007
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001
#endif
