#ifndef TOUR_CURL_STDIO_H
#define TOUR_CURL_STDIO_H
#include "kernel.h"
#include <sys/types.h>
typedef struct tour_curl_file FILE;
extern FILE *stdout,*stderr,*stdin;
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define BUFSIZ 1024
FILE *tour_curl_fopen(const char *,const char *);
int tour_curl_fclose(FILE *);
size_t tour_curl_fread(void *,size_t,size_t,FILE *);
size_t tour_curl_fwrite(const void *,size_t,size_t,FILE *);
int tour_curl_fflush(FILE *);
int tour_curl_ferror(FILE *);
int tour_curl_feof(FILE *);
int tour_curl_fseek(FILE *,long,int);
long tour_curl_ftell(FILE *);
int tour_curl_fputc(int,FILE *);
int tour_curl_fputs(const char *,FILE *);
int tour_curl_fileno(FILE *);
#define fopen tour_curl_fopen
#define fclose tour_curl_fclose
#define fread tour_curl_fread
#define fwrite tour_curl_fwrite
#define fflush tour_curl_fflush
#define ferror tour_curl_ferror
#define feof tour_curl_feof
#define fseek tour_curl_fseek
#define ftell tour_curl_ftell
#define fputc tour_curl_fputc
#define fputs tour_curl_fputs
#define fileno tour_curl_fileno
#define putc tour_curl_fputc
#define putchar(c) tour_curl_fputc(c,stdout)
int remove(const char *);
int rename(const char *,const char *);
#endif
