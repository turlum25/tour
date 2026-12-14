#ifndef TOUR_CURL_SYS_STAT_H
#define TOUR_CURL_SYS_STAT_H
#include <sys/types.h>
#include <time.h>
struct stat { mode_t st_mode; off_t st_size; time_t st_mtime; };
#define S_IFMT 0170000
#define S_IFREG 0100000
#define S_IFDIR 0040000
#define S_ISREG(m) (((m)&S_IFMT)==S_IFREG)
#define S_ISDIR(m) (((m)&S_IFMT)==S_IFDIR)
int tour_curl_stat(const char *,struct stat *);
int tour_curl_fstat(int,struct stat *);
#define stat(...) tour_curl_stat(__VA_ARGS__)
#define fstat(...) tour_curl_fstat(__VA_ARGS__)
#endif
