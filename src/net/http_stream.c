#include "http_stream.h"
#include <string.h>
enum { HEAD, FIXED, CLOSE_BODY, CHUNK_SIZE, CHUNK_BODY, CHUNK_CRLF, TRAILER, DONE };
static int eq(const char *a, unsigned n, const char *b) {
    unsigned i=0; for(;i<n && b[i];i++) { unsigned char c=a[i]; if(c>='A'&&c<='Z')c+=32; if(c!=(unsigned char)b[i])return 0; }
    return i==n && !b[i];
}
static int digit(unsigned char c, unsigned radix) {
    if(c>='0'&&c<='9')return c-'0'<(int)radix?c-'0':-1;
    if(radix==16 && c>='a'&&c<='f')return c-'a'+10;
    if(radix==16 && c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static int number(const char *p,unsigned n,unsigned radix,uint64_t *v) {
    uint64_t x=0; if(!n)return 0;
    for(unsigned i=0;i<n;i++){int d=digit(p[i],radix);if(d<0 || x>(UINT64_MAX-(unsigned)d)/radix)return 0;x=x*radix+(unsigned)d;}
    *v=x;return 1;
}
static int field(const char *p,unsigned n,unsigned *colon) {
    unsigned i=0;for(;i<n&&p[i]!=':';i++){unsigned char c=p[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;}
    *colon=i;return i && i<n;
}
static int header(struct tour_http_stream *s) {
    unsigned i=0, e=0;
    char *p=s->headers;
    while(e+1<s->hlen && !(p[e]=='\r'&&p[e+1]=='\n'))e++;
    if(e<12 || (memcmp(p,"HTTP/1.0 ",9)&&memcmp(p,"HTTP/1.1 ",9)) || p[9]<'2'||p[9]>'5'||digit(p[10],10)<0||digit(p[11],10)<0||(e>12&&p[12]!=' '))return 0;
    s->status=(p[9]-'0')*100+(p[10]-'0')*10+p[11]-'0';i=e+2;
    while(i+1<s->hlen){
        e=i;while(e+1<s->hlen&&!(p[e]=='\r'&&p[e+1]=='\n'))e++;
        if(e==i)break;
        unsigned colon;if(!field(p+i,e-i,&colon))return 0;
        unsigned a=i+colon+1,b=e;while(a<b&&(p[a]==' '||p[a]=='\t'))a++;while(b>a&&(p[b-1]==' '||p[b-1]=='\t'))b--;
        if(eq(p+i,colon,"content-length")){if(s->length_seen||s->chunked||!number(p+a,b-a,10,&s->remaining))return 0;s->length_seen=1;}
        if(eq(p+i,colon,"transfer-encoding")){if(s->chunked||s->length_seen||!eq(p+a,b-a,"chunked"))return 0;s->chunked=1;}
        i=e+2;
    }
    if(s->status==204||s->status==304||(s->length_seen&&!s->remaining)){s->state=DONE;s->complete=1;}
    else s->state=s->chunked?CHUNK_SIZE:s->length_seen?FIXED:CLOSE_BODY;
    return 1;
}
void tour_http_stream_init(struct tour_http_stream *s,tour_body_sink sink,void *arg){memset(s,0,sizeof(*s));s->sink=sink;s->arg=arg;}
static int body(struct tour_http_stream *s,const unsigned char *p,unsigned n){
    if(s->total>UINT64_MAX-n)return 0;
    if(n&&s->sink&&s->status>=200&&s->status<300&&!s->sink(s->arg,p,n))return 0;
    s->total+=n;return 1;
}
int tour_http_stream_feed(struct tour_http_stream *s,const unsigned char *p,unsigned n){
    if(s->failed)return 0;
    while(n){
        if(s->state==HEAD){unsigned char c=*p++;n--;if(s->hlen>=sizeof(s->headers)-1||!c||(c<32&&c!='\r'&&c!='\n'&&c!='\t')||(c=='\n'&&(!s->hlen||s->headers[s->hlen-1]!='\r'))||(s->hlen&&s->headers[s->hlen-1]=='\r'&&c!='\n'))goto bad;
            s->headers[s->hlen++]=c;s->headers[s->hlen]=0;
            if(s->hlen>=4&&!memcmp(s->headers+s->hlen-4,"\r\n\r\n",4)&&!header(s))goto bad;
        } else if(s->state==FIXED||s->state==CHUNK_BODY||s->state==CLOSE_BODY){
            unsigned take=n;if(s->state!=CLOSE_BODY&&s->remaining<take)take=(unsigned)s->remaining;
            if(!body(s,p,take))goto bad;
            p+=take;n-=take;
            if(s->state!=CLOSE_BODY){s->remaining-=take;if(!s->remaining){if(s->state==FIXED){s->state=DONE;s->complete=1;}else{s->state=CHUNK_CRLF;s->chunk_cr=0;}}}
        } else if(s->state==CHUNK_CRLF){if(*p++!=(s->chunk_cr?'\n':'\r'))goto bad;n--;if(s->chunk_cr++){s->state=CHUNK_SIZE;s->llen=0;}}
        else if(s->state==CHUNK_SIZE||s->state==TRAILER){unsigned char c=*p++;n--;
            if(s->llen>=sizeof(s->line)-1||!c||(c<32&&c!='\r'&&c!='\n'&&c!='\t')||(s->llen&&s->line[s->llen-1]=='\r'&&c!='\n'))goto bad;
            if(c=='\n'){if(!s->llen||s->line[s->llen-1]!='\r')goto bad;unsigned len=s->llen-1;
                if(s->state==CHUNK_SIZE){unsigned k=0;while(k<len&&s->line[k]!=';')k++;if(!number(s->line,k,16,&s->remaining))goto bad;s->state=s->remaining?CHUNK_BODY:TRAILER;}
                else if(!len){s->state=DONE;s->complete=1;}else{unsigned colon;if(!field(s->line,len,&colon))goto bad;}
                s->llen=0;
            }else s->line[s->llen++]=c;
        }else goto bad;
    }return 1;
 bad:s->failed=1;s->complete=0;return 0;
}
int tour_http_stream_end(struct tour_http_stream *s,int authenticated){
    if(!s->failed&&s->state==CLOSE_BODY&&authenticated){s->state=DONE;s->complete=1;}
    return !s->failed&&s->complete;
}
