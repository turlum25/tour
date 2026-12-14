#ifndef TOUR_CURL_UNISTD_H
#define TOUR_CURL_UNISTD_H
#include <sys/types.h>
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
int tour_curl_close(int);
int tour_curl_access(const char *,int);
#define close tour_curl_close
#define access tour_curl_access
#define F_OK 0
#define R_OK 4
#define W_OK 2
#endif
