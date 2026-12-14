/* SPDX-License-Identifier: MIT */
#include "kernel.h"
#include "net/curl_port/tour_curl.h"
#include "net/curl_port/file_output.h"
#include "net/tls_roots.h"
#include <curl/curl.h>
#include <string.h>
#include <stdlib.h>
#include "drivers/sleep/sleep.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"

#define CURL_ALLOC_LIMIT (16u*1024u*1024u)
#define PREVIEW_LIMIT 16384u
static int initialized;
static int roots_ready;
static mbedtls_x509_crt cached_roots;

// dont parse all this shit with a tcp connection already open
static int prepare_roots(void)
{
    if (roots_ready) return 1;
    mbedtls_x509_crt_init(&cached_roots);
    int rc = mbedtls_x509_crt_parse(&cached_roots, tour_ca_bundle,
                                   sizeof(tour_ca_bundle));
    if (rc != 0) {
        mbedtls_x509_crt_free(&cached_roots);
        print("TLS CA store could not be loaded completely\n");
        return 0;
    }
    roots_ready = 1;
    return 1;
}

static CURLcode attach_roots(CURL *handle, void *ssl_ctx, void *arg)
{
    (void)handle;
    (void)arg;
    if (!roots_ready || !ssl_ctx) return CURLE_SSL_CERTPROBLEM;
    mbedtls_ssl_conf_ca_chain((mbedtls_ssl_config *)ssl_ctx, &cached_roots, NULL);
    return CURLE_OK;
}
static void *tour_alloc_malloc(size_t n){return n&&n<=CURL_ALLOC_LIMIT?malloc(n):0;}
static void tour_alloc_free(void *p){if(p)free(p);}
static void *tour_alloc_realloc(void *p,size_t n){if(!n){tour_alloc_free(p);return 0;}return n<=CURL_ALLOC_LIMIT?realloc(p,n):0;}
static char *tour_alloc_strdup(const char *s){size_t n=strlen(s)+1;char *p=tour_alloc_malloc(n);if(p)memcpy(p,s,n);return p;}
static void *tour_alloc_calloc(size_t n,size_t s){if(!s||!n||n>CURL_ALLOC_LIMIT/s)return 0;void *p=tour_alloc_malloc(n*s);if(p)memset(p,0,n*s);return p;}
struct capture {uint64_t total;size_t used;unsigned char *preview;struct tour_file_output *file;CURL *handle;};
static size_t consume(char *p,size_t size,size_t n,void *arg){
    struct capture *c=arg;if(size&&n>SIZE_MAX/size)return 0;size_t bytes=size*n;
    if(bytes>UINT64_MAX-c->total)return 0;
    if(c->file){
        long status=0;
        if(curl_easy_getinfo(c->handle,CURLINFO_RESPONSE_CODE,&status)!=CURLE_OK)return 0;
        if(status>=300 && status<400)return bytes;
        if(status!=200 || !tour_file_write(c->file,p,bytes))return 0;
    }
    c->total+=bytes;
    if(c->preview){size_t room=PREVIEW_LIMIT-c->used;size_t take=bytes<room?bytes:room;memcpy(c->preview+c->used,p,take);c->used+=take;}
    return bytes;
}
static void number(uint64_t n){char b[21];unsigned i=sizeof(b)-1;b[i]=0;do{b[--i]='0'+n%10;n/=10;}while(n);print(b+i);}

#define DOWNLOAD_BLOCK_BYTES 500000ULL
#define DOWNLOAD_BLOCK_MS 30000ULL
#define DOWNLOAD_START_MS 60000ULL
#define DOWNLOAD_REFRESH_MS 5000ULL
struct download_progress {
    uint64_t started, body_started, last_byte, last_draw;
    uint64_t now_bytes, total_bytes;
    unsigned width;
    int body_active, timeout_reason;
};

static uint64_t download_budget(uint64_t total)
{
    return (total / DOWNLOAD_BLOCK_BYTES +
            (total % DOWNLOAD_BLOCK_BYTES != 0)) * DOWNLOAD_BLOCK_MS;
}

static char *download_decimal(char *out, uint64_t n)
{
    char tmp[21];
    unsigned used=0;
    do { tmp[used++]=(char)('0'+n%10); n/=10; } while(n);
    while(used) *out++=tmp[--used];
    return out;
}

static char *download_mb(char *out, uint64_t n)
{
    unsigned fraction=(unsigned)((n%1000000ULL)/10000ULL);
    out=download_decimal(out,n/1000000ULL);
    *out++='.'; *out++=(char)('0'+fraction/10); *out++=(char)('0'+fraction%10);
    return out;
}

static void download_draw(struct download_progress *p)
{
    char line[80], *end=line;
    end=download_mb(end,p->now_bytes);
    *end++='M'; *end++='B'; *end++='/';
    if(p->total_bytes) end=download_mb(end,p->total_bytes);
    else *end++='?';
    *end++='M'; *end++='B'; *end=0;
    while(p->width) { put_char('\b',VGA_COLOR_WHITE); --p->width; }
    print(line);
    p->width=(unsigned)(end-line);
}

// dont put a fucking 90 second limit on every download
static int download_progress_cb(void *arg,curl_off_t total,curl_off_t received,
                                curl_off_t upload_total,curl_off_t uploaded)
{
    struct download_progress *p=arg;
    uint64_t t=get_ticks(), n=received>0?(uint64_t)received:0;
    uint64_t size=total>0?(uint64_t)total:0;
    (void)upload_total; (void)uploaded;
    if(n<p->now_bytes) {
        p->body_active=0;
        p->last_byte=t;
        p->started=t;
    }
    if((size||n)&&!p->body_active) {
        p->body_active=1;
        p->body_started=t;
        p->last_byte=t;
    }
    if(n>p->now_bytes) p->last_byte=t;
    p->now_bytes=n;
    p->total_bytes=size;
    if(!p->width || t-p->last_draw>=DOWNLOAD_REFRESH_MS) {
        download_draw(p);
        p->last_draw=t;
    }
    if(!p->body_active) {
        if(t-p->started>=DOWNLOAD_START_MS) p->timeout_reason=1;
    } else if(!size||n<size) {
        if(t-p->last_byte>=DOWNLOAD_BLOCK_MS) p->timeout_reason=2;
        else if(size && t-p->body_started>=download_budget(size)) p->timeout_reason=3;
    }
    return p->timeout_reason!=0;
}

static void download_finish(struct download_progress *p,CURL *h)
{
    curl_off_t n=0,total=-1;
    if(curl_easy_getinfo(h,CURLINFO_SIZE_DOWNLOAD_T,&n)==CURLE_OK && n>=0)
        p->now_bytes=(uint64_t)n;
    if(curl_easy_getinfo(h,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&total)==CURLE_OK && total>=0)
        p->total_bytes=(uint64_t)total;
    download_draw(p);
    print("\n");
    p->width=0;
    if(p->timeout_reason==1) print("Download timed out waiting for response\n");
    if(p->timeout_reason==2) print("Download timed out: no progress for 30 seconds\n");
    if(p->timeout_reason==3) print("Download timed out: size-based time allowance exceeded\n");
}

static int transfer(const char *url,const char *post,int mode,const char *output,int follow,int head){
    CURLcode rc;CURL *h=0;struct curl_slist *headers=0;long status=0;int ok=0;
    struct capture cap={0};
    struct download_progress progress={0};
    char error[CURL_ERROR_SIZE]={0};
    uint64_t start, elapsed;
    curl_off_t connected=0, secured=0;
    if(!url||!*url){print("URL required\n");return 0;}
    if(!initialized){
        rc=curl_global_init_mem(CURL_GLOBAL_DEFAULT,tour_alloc_malloc,tour_alloc_free,tour_alloc_realloc,tour_alloc_strdup,tour_alloc_calloc);
        if(rc!=CURLE_OK){print("libcurl init failed: ");print(curl_easy_strerror(rc));print("\n");return 0;}initialized=1;
    }
    if(!roots_ready){
        start=get_ticks();
        print("Preparing TLS trust store (once per boot)...\n");
        if(!prepare_roots())return 0;
        print("TLS trust store ready, ticks: ");number(get_ticks()-start);print("\n");
    }
    h=curl_easy_init();if(!h){print("libcurl handle allocation failed\n");return 0;}
    cap.handle=h;
    if(output){cap.file=tour_file_begin(output);if(!cap.file){curl_easy_cleanup(h);return 0;}}
    if(mode==TOUR_CURL_PREVIEW_BODY){cap.preview=malloc(PREVIEW_LIMIT);if(!cap.preview){rc=CURLE_OUT_OF_MEMORY;goto done;}}
#define SET(k,v) do{rc=curl_easy_setopt(h,(k),(v));if(rc!=CURLE_OK)goto done;}while(0)
    SET(CURLOPT_ERRORBUFFER,error);
    SET(CURLOPT_URL,url);
    SET(CURLOPT_DEFAULT_PROTOCOL,"http");
    SET(CURLOPT_PROTOCOLS_STR,mode==TOUR_CURL_DISCORD?"https":"http,https");
    SET(CURLOPT_REDIR_PROTOCOLS_STR,!strncmp(url,"https://",8)?"https":"http,https");
    SET(CURLOPT_FOLLOWLOCATION,(follow&&!post)?1L:0L);
    if(head){SET(CURLOPT_NOBODY,1L);SET(CURLOPT_HEADER,1L);}
    if(output){SET(CURLOPT_FAILONERROR,1L);}
    SET(CURLOPT_MAXREDIRS,5L);
    SET(CURLOPT_SSL_VERIFYPEER,1L);
    SET(CURLOPT_SSL_VERIFYHOST,2L);
    SET(CURLOPT_SSLVERSION,(long)(CURL_SSLVERSION_TLSv1_2|CURL_SSLVERSION_MAX_TLSv1_3));
    SET(CURLOPT_CAINFO,(char *)0);
    SET(CURLOPT_CAPATH,(char *)0);
    SET(CURLOPT_SSL_CTX_FUNCTION,attach_roots);
    SET(CURLOPT_FRESH_CONNECT,1L);
    SET(CURLOPT_FORBID_REUSE,1L);
    SET(CURLOPT_SSL_SESSIONID_CACHE,0L);
    SET(CURLOPT_NOSIGNAL,1L);
    SET(CURLOPT_HTTP_VERSION,(long)CURL_HTTP_VERSION_1_1);
    SET(CURLOPT_CONNECTTIMEOUT_MS,30000L);
    SET(CURLOPT_TIMEOUT_MS,mode==TOUR_CURL_COUNT_BODY?0L:90000L);
    if(mode==TOUR_CURL_COUNT_BODY){
        SET(CURLOPT_NOPROGRESS,0L);
        SET(CURLOPT_XFERINFOFUNCTION,download_progress_cb);
        SET(CURLOPT_XFERINFODATA,&progress);
    }
    SET(CURLOPT_USERAGENT,"TOUR/0.08 libcurl/" LIBCURL_VERSION);
    SET(CURLOPT_WRITEFUNCTION,consume);SET(CURLOPT_WRITEDATA,&cap);
    if(post){
        headers=curl_slist_append(0,mode==TOUR_CURL_DISCORD?"Content-Type: application/json":"Content-Type: text/plain");
        if(!headers){rc=CURLE_OUT_OF_MEMORY;goto done;}
        SET(CURLOPT_HTTPHEADER,headers);SET(CURLOPT_POST,1L);SET(CURLOPT_POSTFIELDS,post);SET(CURLOPT_POSTFIELDSIZE_LARGE,(curl_off_t)strlen(post));
    }
    start=get_ticks();
    progress.started=start;
    rc=curl_easy_perform(h);
    if(mode==TOUR_CURL_COUNT_BODY){
        download_finish(&progress,h);
        if(rc==CURLE_ABORTED_BY_CALLBACK && progress.timeout_reason)
            rc=CURLE_OPERATION_TIMEDOUT;
    }
    elapsed=get_ticks()-start;
    curl_easy_getinfo(h,CURLINFO_RESPONSE_CODE,&status);
    curl_easy_getinfo(h,CURLINFO_CONNECT_TIME_T,&connected);
    curl_easy_getinfo(h,CURLINFO_APPCONNECT_TIME_T,&secured);
    if(mode!=TOUR_CURL_DISCORD){
        print("TCP connect ms: ");number(connected>0?(uint64_t)connected/1000:0);print("\n");
        print("TLS ready ms: ");number(secured>0?(uint64_t)secured/1000:0);print("\n");
        print("Transfer ticks: ");number(elapsed);print("\n");
    }
    if(mode==TOUR_CURL_DISCORD){
        if(rc==CURLE_OK&&(status==200||status==204)){print("Discord: hi it's tour sent\n");ok=1;}
        else{print("Discord delivery not confirmed. Check the channel before retrying.\n");}
    }else{
        if(cap.preview){for(size_t i=0;i<cap.used;i++){unsigned char c=cap.preview[i];if(c=='\n'||c=='\r'||c=='\t'||(c>=32&&c<127))put_char((char)c,VGA_COLOR_WHITE);}if(cap.total>cap.used)print("\n[preview truncated; full body counted]\n");}
        print("\nBody bytes: ");number(cap.total);print("\n");ok=rc==CURLE_OK;
    }
 done:
    print("HTTP status: ");number(status>0?(uint64_t)status:0);print("\n");
    if(rc!=CURLE_OK){print("libcurl: ");print(curl_easy_strerror(rc));print("\n");}
    if(rc!=CURLE_OK && mode!=TOUR_CURL_DISCORD && !progress.timeout_reason && error[0]){print("Detail: ");print(error);print("\n");}
    if(headers)curl_slist_free_all(headers);curl_easy_cleanup(h);if(cap.preview)free(cap.preview);
    if(cap.file)ok=tour_file_finish(cap.file,rc==CURLE_OK && status==200);
    return ok;
#undef SET
}

int tour_curl_transfer(const char *url,const char *post,int mode)
{
    return transfer(url,post,mode,0,1,0);
}

/* TOUR has its own commands. libcurl is an internal implementation. */
extern char current_directory[256];
extern uint8_t sata_mounted, nvme_mounted;
void tour_fetch(const char *url)
{
    char path[256], name[129];
    const char *p, *end, *start;
    unsigned n=0;
    while(*url==' ' || *url=='\t') ++url;
    if(!strncmp(url,"https://",8)) p=url+8;
    else if(!strncmp(url,"http://",7)) p=url+7;
    else {print("Usage: fetch http(s)://HOST/FILE\n");return;}
    for(end=p;*end;end++) if((unsigned char)*end<=32 || (unsigned char)*end>=127){print("Invalid URL\n");return;}
    if(!*p || *p=='/' || *p=='?' || *p=='#'){print("Invalid URL\n");return;}
    while(*p && *p!='/' && *p!='?' && *p!='#') p++;
    start=p; end=p;
    while(*end && *end!='?' && *end!='#') {if(*end=='/')start=end+1;end++;}
    while(start<end && n<sizeof(name)-1) {
        unsigned char c=(unsigned char)*start++;
        name[n++]=((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_')?c:'_';
    }
    name[n]=0;
    if(!n || !strcmp(name,".") || !strcmp(name,".."))strcpy(name,"download.bin");
    /* Prefer the current writable directory; otherwise the first mounted disk. */
    const char *dir=0;
    if((sata_mounted && (!strcmp(current_directory,"/sata")||!strncmp(current_directory,"/sata/",6))) ||
       (nvme_mounted && (!strcmp(current_directory,"/nvme")||!strncmp(current_directory,"/nvme/",6)))) dir=current_directory;
    else if(sata_mounted)dir="/sata/";
    else if(nvme_mounted)dir="/nvme/";
    if(!dir){print("Fetch needs a writable mounted disk (/sata/ or /nvme/).\n");return;}
    unsigned len=strlen(dir), size=strlen(name);
    if(len+size+1>240){print("Download path too long\n");return;}
    strcpy(path,dir);if(len && path[len-1]!='/')path[len++]='/';strcpy(path+len,name);
    print("Downloading to ");print(path);print("\n");
    transfer(url,0,TOUR_CURL_COUNT_BODY,path,1,0);
}
