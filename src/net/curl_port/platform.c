/* SPDX-License-Identifier: MIT */
#include "kernel.h"
#include "drivers/sleep/sleep.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>

extern int sys_fs_stat(const char *,unsigned int *,int *);
extern int sys_fs_read_at(const char *,char *,size_t,size_t);
extern struct tm *mbedtls_platform_gmtime_r(const time_t *,struct tm *);
struct tour_curl_file {
    int console, error, eof;
    unsigned int size, pos;
    char path[256];
};
static struct tour_curl_file cout={.console=1},cerr={.console=2},cin={.console=3};
FILE *stdout=&cout,*stderr=&cerr,*stdin=&cin;

int clock_gettime(int id,struct timespec *ts) {
    if(id!=CLOCK_MONOTONIC||!ts){errno=EINVAL;return -1;}
    uint64_t ms=get_ticks();ts->tv_sec=(time_t)(ms/1000);ts->tv_nsec=(long)((ms%1000)*1000000);return 0;
}
struct tm *gmtime_r(const time_t *t,struct tm *tm){return mbedtls_platform_gmtime_r(t,tm);}
char *getenv(const char *key){(void)key;return 0;}
void *memchr(const void *p,int c,size_t n){const unsigned char *s=p;while(n--){if(*s==(unsigned char)c)return (void*)s;s++;}return 0;}
char *strrchr(const char *p,int c){const char *r=0;do{if((unsigned char)*p==(unsigned char)c)r=p;}while(*p++);return (char*)r;}
char *strdup(const char *s){size_t n=strlen(s)+1;char *p=malloc(n);if(p)memcpy(p,s,n);return p;}
size_t strspn(const char *s,const char *accept){size_t n=0;while(s[n]&&strchr(accept,s[n]))n++;return n;}
size_t strcspn(const char *s,const char *reject){size_t n=0;while(s[n]&&!strchr(reject,s[n]))n++;return n;}
char *strpbrk(const char *s,const char *accept){while(*s){if(strchr(accept,*s))return (char*)s;s++;}return 0;}
char *strerror(int e) {
    switch(e){case 0:return "Success";case ENOMEM:return "Out of memory";case EINVAL:return "Invalid argument";case EAGAIN:return "Try again";
    case ECONNREFUSED:return "Connection refused";case ECONNRESET:return "Connection reset";case ECONNABORTED:return "Connection aborted";
    case EINPROGRESS:return "Connection in progress";case ETIMEDOUT:return "Timed out";case ENETUNREACH:return "Network unreachable";
    case EHOSTUNREACH:return "Host unreachable";case ENOENT:return "File not found";case EIO:return "I/O error";case EBADF:return "Bad descriptor";
    case EACCES:return "Access denied";case ENOSYS:return "Not supported";default:return "TOUR system error";}
}
int tour_curl_stat(const char *path,struct stat *st) {
    unsigned int size;int dir;
    if(!path||!st||strlen(path)>=256){errno=EINVAL;return -1;}
    if(sys_fs_stat(path,&size,&dir)<0){errno=ENOENT;return -1;}
    memset(st,0,sizeof(*st));st->st_mode=dir?S_IFDIR:S_IFREG;st->st_size=size;return 0;
}
int tour_curl_fstat(int fd,struct stat *st){(void)fd;(void)st;errno=ENOSYS;return -1;}
FILE *tour_curl_fopen(const char *path,const char *mode) {
    struct stat st;
    if(!mode||(strcmp(mode,"r")&&strcmp(mode,"rb"))){errno=EACCES;return 0;}
    if(tour_curl_stat(path,&st)<0)return 0;
    if(!S_ISREG(st.st_mode)){errno=EISDIR;return 0;}
    FILE *f=malloc(sizeof(*f));if(!f){errno=ENOMEM;return 0;}
    memset(f,0,sizeof(*f));strcpy(f->path,path);f->size=(unsigned int)st.st_size;return f;
}
int tour_curl_fclose(FILE *f){if(!f||f->console){errno=EBADF;return EOF;}free(f);return 0;}
size_t tour_curl_fread(void *p,size_t size,size_t count,FILE *f) {
    if(!size||!count)return 0;
    if(!f||f->console||!p||count>SIZE_MAX/size){if(f)f->error=1;errno=EINVAL;return 0;}
    size_t n=size*count,remaining=f->size-f->pos;
    if(n>remaining)n=remaining;
    if(n>0x7fffffffU){f->error=1;errno=EINVAL;return 0;}
    if(!n){f->eof=1;return 0;}
    int got=sys_fs_read_at(f->path,p,n,f->pos);
    if(got<0||(size_t)got>n){f->error=1;errno=EIO;return 0;}
    f->pos+=(unsigned int)got;if((size_t)got<size*count)f->eof=1;
    return (size_t)got/size;
}
size_t tour_curl_fwrite(const void *p,size_t size,size_t count,FILE *f) {
    if(!size||!count)return 0;
    if(!f||(f->console!=1&&f->console!=2)||!p||count>SIZE_MAX/size){if(f)f->error=1;errno=EINVAL;return 0;}
    const unsigned char *b=p;size_t n=size*count;
    for(size_t i=0;i<n;i++) {unsigned char c=b[i];if(c=='\n'||c=='\r'||c=='\t'||(c>=32&&c<127))put_char((char)c,VGA_COLOR_WHITE);}
    return count;
}
int tour_curl_fflush(FILE *f){if(f&&f->error)return EOF;return 0;}
int tour_curl_ferror(FILE *f){return !f||f->error;}
int tour_curl_feof(FILE *f){return f&&f->eof;}
int tour_curl_fseek(FILE *f,long offset,int whence){
    if(!f||f->console){errno=EBADF;return -1;}
    long long base;
    if(whence==SEEK_SET)base=0;else if(whence==SEEK_CUR)base=f->pos;else if(whence==SEEK_END)base=f->size;else{errno=EINVAL;return -1;}
    long long target=base+offset;if(target<0||target>f->size){errno=EINVAL;return -1;}f->pos=(unsigned int)target;f->eof=0;return 0;
}
long tour_curl_ftell(FILE *f){if(!f||f->console||f->pos>(unsigned long)LONG_MAX){errno=EBADF;return -1;}return (long)f->pos;}
int tour_curl_fputc(int c,FILE *f){unsigned char b=(unsigned char)c;return tour_curl_fwrite(&b,1,1,f)==1?b:EOF;}
int tour_curl_fputs(const char *s,FILE *f){size_t n=strlen(s);return tour_curl_fwrite(s,1,n,f)==n?0:EOF;}
int tour_curl_fileno(FILE *f){if(f&&f->console)return f->console==3?0:f->console;errno=EBADF;return -1;}
int tour_curl_close(int fd){(void)fd;errno=ENOSYS;return -1;}
int tour_curl_access(const char *path,int mode){struct stat st;if(mode&W_OK){errno=EACCES;return -1;}return tour_curl_stat(path,&st);}
