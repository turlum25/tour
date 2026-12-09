#ifndef _TLIBC_DIRENT_H
#define _TLIBC_DIRENT_H

#define NULL ((void *)0)

#define DT_UNKNOWN 0
#define DT_DIR     4
#define DT_REG     8

struct dirent {
    unsigned int d_ino;
    unsigned char d_type;
    char d_name[256];
};

typedef struct {
    char path[256];
    unsigned int index;
    struct dirent current;
} DIR;

static inline DIR *opendir(const char *name) {
    if (!name) return NULL;
    static DIR _dir;
    unsigned int i = 0;
    while (i < 255 && name[i] != '\0') { _dir.path[i] = name[i]; i++; }
    _dir.path[i] = '\0';
    _dir.index = 0;
    return &_dir;
}

static inline struct dirent *readdir(DIR *dirp) {
    if (!dirp) return NULL;
    struct { char name[256]; int is_dir; } raw;
    int ret;
    asm volatile ("mov $13, %%eax; int $0x80" : "=a"(ret) : "b"(dirp->path), "c"(dirp->index), "d"(&raw) : "memory");
    if (ret <= 0) return NULL;
    dirp->index++;
    unsigned int i = 0;
    while (i < 255 && raw.name[i] != '\0') { dirp->current.d_name[i] = raw.name[i]; i++; }
    dirp->current.d_name[i] = '\0';
    dirp->current.d_ino = dirp->index;
    dirp->current.d_type = raw.is_dir ? DT_DIR : DT_REG;
    return &dirp->current;
}

static inline int closedir(DIR *dirp) {
    (void)dirp;
    return 0;
}

#endif
