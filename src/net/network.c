#include "kernel.h"
#include "net/network.h"
#include "net/tls.h"
#include "net/http_stream.h"
#include <string.h>
#include "lwip/ethip6.h"
#include "drivers/net/rtl8139.h"
#include "drivers/usb.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/timeouts.h"
#include "lwip/sys.h"
#include "lwip/prot/ip4.h"
#include "lwip/raw.h"
#include "lwip/udp.h"
#include "lwip/tcp.h"
#include "lwip/icmp.h"
#include "lwip/prot/icmp.h"
#include "lwip/inet_chksum.h"
#include "netif/ethernet.h"
#ifdef TOUR_SOCKET_PREVIEW
#include "lwip/tcpip.h"
#include "net/socket_port/worker.h"
#include "system/task.h"
#ifdef TOUR_CURL_PREVIEW
#include "net/curl_port/tour_curl.h"
#endif
static int raw_active;
#endif
static struct netif nic;
static int started, online, polling;
static uint8_t frame[1522], mac[6];
static uint32_t received, transmitted, dropped;
static err_t transmit(struct netif *n, struct pbuf *p) {
    (void)n;
    uint8_t data[1518];
    if(p->tot_len>sizeof(data) || pbuf_copy_partial(p,data,p->tot_len,0)!=p->tot_len) return ERR_BUF;
    if(!rtl8139_send(data,p->tot_len)) {++dropped;return ERR_IF;}
    ++transmitted; return ERR_OK;
}
static err_t interface_init(struct netif *n) {
    n->name[0]='t';n->name[1]='r';n->mtu=1500;n->hwaddr_len=6;
    memcpy(n->hwaddr,mac,6);n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_ETHERNET;
    n->output=etharp_output;n->output_ip6=ethip6_output;
    n->flags |= NETIF_FLAG_MLD6;
    n->linkoutput=transmit;return ERR_OK;
}
void network_init(void) {
    if(started) return;
#ifdef TOUR_SOCKET_PREVIEW
    tcpip_init(0,0);
    tour_lwip_worker_step();
    LOCK_TCPIP_CORE();
    started=1;
#else
    lwip_init();started=1;
#endif
    print("[net] lwIP awake. The internet has been warned.\n");
    if(!rtl8139_init(mac)) {print("[net] No RTL8139 found; loopback only.\n");goto init_done;}
    ip4_addr_t zero;ip4_addr_set_zero(&zero);
    if(!netif_add(&nic,&zero,&zero,&zero,0,interface_init,ethernet_input)) goto init_done;
    online=1;netif_set_default(&nic);
    // ipv6 now too cause ipv4 apparently wasnt enough
    netif_create_ip6_linklocal_address(&nic, 1);
    netif_set_ip6_autoconfig_enabled(&nic, 1);
    netif_set_up(&nic);
    if(rtl8139_link()) netif_set_link_up(&nic);
    if(dhcp_start(&nic)!=ERR_OK) print("[net] DHCP failed to start.\n");
init_done:
#ifdef TOUR_SOCKET_PREVIEW
    UNLOCK_TCPIP_CORE();
#endif
    return;
}
void network_poll(void) {
    if(!started || polling) return;
#ifdef TOUR_SOCKET_PREVIEW
    if(tour_lwip_in_worker()) return;
    usb_poll();
    if(!raw_active) tour_lwip_worker_step();
    LOCK_TCPIP_CORE();
#endif
    polling=1; // Do NOT call this from IRQ0. lwIP is not a magical thread-safe potato.
    if(online) {
        int link=rtl8139_link();
        if(link && !netif_is_link_up(&nic)) netif_set_link_up(&nic);
        else if(!link && netif_is_link_up(&nic)) netif_set_link_down(&nic);
        for(unsigned i=0;i<32;i++) {
            int n=rtl8139_receive(frame,sizeof(frame));
            if(n==0)break;
            if(n<0){++dropped;continue;}
            struct pbuf *p=pbuf_alloc(PBUF_RAW,(u16_t)n,PBUF_POOL);
            if(!p){++dropped;continue;}
            if(pbuf_take(p,frame,(u16_t)n)!=ERR_OK || nic.input(p,&nic)!=ERR_OK){pbuf_free(p);++dropped;}
            else ++received;
        }
    }
    netif_poll_all(); sys_check_timeouts(); polling=0;
#ifdef TOUR_SOCKET_PREVIEW
    UNLOCK_TCPIP_CORE();
    if(!raw_active) tour_lwip_worker_step();
#endif
}
static void wait_tick(void) {network_poll(); asm volatile("nop" ::: "memory");}
static int expired(uint32_t start,uint32_t ms) {return (uint32_t)(sys_now()-start)>=ms;}
static void show_ip(const ip_addr_t *a) {char s[IPADDR_STRLEN_MAX]; if(ipaddr_ntoa_r(a,s,sizeof(s))) print(s);}
static void show_ip4(const ip4_addr_t *a) {char s[16]; if(ip4addr_ntoa_r(a,s,sizeof(s))) print(s);}
/* One foreground DNS request at a time; a timed-out request keeps its own token.
 * We don't pass a stack address to an asynchronous callback. That would be cursed. */
static unsigned dns_token;static int dns_done;static ip_addr_t dns_result;
static void dns_reply(const char *name,const ip_addr_t *ip,void *arg) {
    (void)name;if((uintptr_t)arg!=dns_token)return;
    if(ip){dns_result=*ip;dns_done=1;}else dns_done=-1;
}
static int resolve_family(const char *host,ip_addr_t *ip,u8_t family) {
    if(ipaddr_aton(host,ip)) {
        if(family==LWIP_DNS_ADDRTYPE_IPV4 && !IP_IS_V4(ip))return 0;
        if(family==LWIP_DNS_ADDRTYPE_IPV6 && !IP_IS_V6(ip))return 0;
        return 1;
    }
    if(!online)return 0;
    if(!++dns_token)++dns_token;dns_done=0;
    err_t r=dns_gethostbyname_addrtype(host,ip,dns_reply,(void*)(uintptr_t)dns_token,family);
    if(r==ERR_OK)return 1;
    if(r!=ERR_INPROGRESS)return 0;
    uint32_t start=sys_now();while(!dns_done&&!expired(start,12000))wait_tick();
    if(dns_done==1){*ip=dns_result;return 1;}
    ++dns_token;return 0;
}
static int resolve(const char *host,ip_addr_t *ip) {
    return resolve_family(host,ip,LWIP_DNS_ADDRTYPE_IPV4_IPV6);
}
static int ping_done;static uint16_t ping_seq;static ip_addr_t ping_target;
static u8_t ping_reply(void *arg,struct raw_pcb *pcb,struct pbuf *p,const ip_addr_t *addr) {
    (void)arg;(void)pcb;uint8_t first;struct icmp_echo_hdr h;
    if(!ip_addr_cmp(addr,&ping_target)||pbuf_copy_partial(p,&first,1,0)!=1)return 0;
    unsigned off=(first&15)*4;
    if(off<20||pbuf_copy_partial(p,&h,sizeof(h),off)!=sizeof(h))return 0;
    if(ICMPH_TYPE(&h)==ICMP_ER&&h.id==lwip_htons(0x544f)&&h.seqno==lwip_htons(ping_seq)) {
        ping_done=1;pbuf_free(p);return 1;
    }return 0;
}
static void ping(const char *host) {
    if(!resolve_family(host,&ping_target,LWIP_DNS_ADDRTYPE_IPV4)){print("DNS/address failed\n");return;}
    struct raw_pcb *pcb=raw_new(IP_PROTO_ICMP);if(!pcb){print("No ICMP PCB\n");return;}
    raw_recv(pcb,ping_reply,0);
    for(int i=0;i<3;i++) {
        struct pbuf *p=pbuf_alloc(PBUF_IP,sizeof(struct icmp_echo_hdr),PBUF_RAM);
        if(!p)break; struct icmp_echo_hdr *h=p->payload;memset(h,0,sizeof(*h));
        ICMPH_TYPE_SET(h,ICMP_ECHO);h->id=lwip_htons(0x544f);h->seqno=lwip_htons(++ping_seq);h->chksum=inet_chksum(h,sizeof(*h));
        ping_done=0;uint32_t start=sys_now();err_t r=raw_sendto(pcb,p,&ping_target);pbuf_free(p);
        if(r!=ERR_OK){print("ICMP send failed\n");break;}
        while(!ping_done&&!expired(start,2000))wait_tick();
        if(ping_done){print("Reply from ");show_ip(&ping_target);print(": ");print_uint(sys_now()-start);print(" ms\n");}else print("Request timed out\n");
    }raw_remove(pcb);
}
static int loop_done;
static void loop_recv(void *arg,struct udp_pcb *pcb,struct pbuf *p,const ip_addr_t *addr,u16_t port) {
    (void)arg;(void)pcb;(void)addr;(void)port;char text[4];
    if(pbuf_copy_partial(p,text,4,0)==4&&!memcmp(text,"TOUR",4))loop_done=1;
    pbuf_free(p);
}
static void looptest(void) {
    struct udp_pcb *a=udp_new(),*b=udp_new();struct pbuf *p=0;ip_addr_t local;
    ipaddr_aton("127.0.0.1",&local);loop_done=0;
    if(!a||!b||udp_bind(b,&local,4242)!=ERR_OK)goto done;
    udp_recv(b,loop_recv,0);p=pbuf_alloc(PBUF_TRANSPORT,4,PBUF_RAM);
    if(!p||pbuf_take(p,"TOUR",4)!=ERR_OK||udp_sendto(a,p,&local,4242)!=ERR_OK)goto done;
    uint32_t start=sys_now();while(!loop_done&&!expired(start,1000))wait_tick();
 done: if(p)pbuf_free(p);if(a)udp_remove(a);if(b)udp_remove(b);
    print(loop_done?"UDP loopback PASS\n":"UDP loopback FAIL\n");
}
static struct tcp_pcb *http_pcb;
static int http_done, http_truncated;
static unsigned http_bytes;
static char request[2048], response[16385];
struct http_url {char authority[260], host[254], path[768]; u16_t port; int tls;};
static int parse_http_url(const char *s,struct http_url *u) {
    unsigned n=0, h=0, p=0, port=80;
    u->tls=0;
    if(!strncmp(s,"https://",8)){s+=8;port=443;u->tls=1;}
    else if(!strncmp(s,"http://",7))s+=7;
    while(*s && *s!='/' && *s!='?' && *s!='#') {
        if(n+1>=sizeof(u->authority))return 0;
        u->authority[n++]=*s++;
    }
    u->authority[n]=0;
    if(u->authority[0]=='[') {
        h=1;unsigned k=0;
        while(h<n && u->authority[h]!=']') {
            unsigned char c=u->authority[h++];
            if(k+1>=sizeof(u->host)||!(isxdigit(c)||c==':'||c=='.'))return 0;
            u->host[k++]=c;
        }
        if(h==n || !k || u->tls)return 0;
        u->host[k]=0;h++;
        ip_addr_t ip;
        if(!ipaddr_aton(u->host,&ip)||!IP_IS_V6(&ip))return 0;
    } else {
        while(h<n && u->authority[h]!=':') {
            unsigned char c=u->authority[h];
            if(h+1>=sizeof(u->host)||!(isalnum(c)||c=='.'||c=='-'))return 0;
            u->host[h++]=c;
        }
        u->host[h]=0;if(!h)return 0;
    }
    if(h<n) {
        port=0;if(u->authority[h]!=':'||++h==n)return 0;
        while(h<n){unsigned char c=u->authority[h++];if(c<'0'||c>'9')return 0;port=port*10+c-'0';if(port>65535)return 0;}
        if(!port)return 0;
    }
    u->port=(u16_t)port;
    if(*s!='/')u->path[p++]='/';
    while(*s && *s!='#') {
        unsigned char c=*s++;
        if(c<=32||c>=127||p+1>=sizeof(u->path))return 0;
        u->path[p++]=c;
    }
    u->path[p]=0;return 1;
}
static void http_error(void *arg,err_t err){(void)arg;(void)err;http_pcb=0;http_done=-1;}
static err_t http_receive(void *arg,struct tcp_pcb *t,struct pbuf *p,err_t err) {
    (void)arg;
    if(!p){
        tcp_err(t,0);tcp_recv(t,0);
        if(tcp_close(t)==ERR_OK){http_pcb=0;http_done=1;return ERR_OK;}
        tcp_abort(t);http_pcb=0;http_done=-1;return ERR_ABRT;
    }
    if(err!=ERR_OK){pbuf_free(p);tcp_abort(t);http_pcb=0;http_done=-1;return ERR_ABRT;}
    unsigned room=sizeof(response)-1-http_bytes;
    unsigned n=p->tot_len<room?p->tot_len:room;
    http_bytes+=pbuf_copy_partial(p,response+http_bytes,(u16_t)n,0);
    response[http_bytes]=0;
    tcp_recved(t,p->tot_len);
    int overflow=p->tot_len>room;
    pbuf_free(p);
    if(overflow){tcp_abort(t);http_pcb=0;http_truncated=1;http_done=1;return ERR_ABRT;}
    return ERR_OK;
}
static err_t http_connected(void *arg,struct tcp_pcb *t,err_t err) {
    (void)arg;
    if(err!=ERR_OK||tcp_write(t,request,(u16_t)strlen(request),TCP_WRITE_FLAG_COPY)!=ERR_OK){tcp_abort(t);http_pcb=0;http_done=-1;return ERR_ABRT;}
    tcp_output(t);return ERR_OK;
}
static int http_exchange(const struct http_url *u,const char *body) {
    ip_addr_t ip;int len;
    http_done=0;http_bytes=0;http_truncated=0;response[0]=0;
    if(!resolve(u->host,&ip)){print("DNS failed\n");return 0;}
    if(u->tls && body)len=snprintf(request,sizeof(request),"POST %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: TOUR/0.08\r\nAccept: */*\r\nAccept-Encoding: identity\r\nContent-Type: text/plain\r\nContent-Length: %u\r\nConnection: close\r\n\r\n%s",u->path,u->authority,(unsigned)strlen(body),body);
    else if(u->tls)len=snprintf(request,sizeof(request),"GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: TOUR/0.08\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",u->path,u->authority);
    else if(body)len=snprintf(request,sizeof(request),"POST %s HTTP/1.0\r\nHost: %s\r\nContent-Type: text/plain\r\nContent-Length: %u\r\nConnection: close\r\n\r\n%s",u->path,u->authority,(unsigned)strlen(body),body);
    else len=snprintf(request,sizeof(request),"GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",u->path,u->authority);
    if(len<0||(unsigned)len>=sizeof(request)){print("HTTP request too long\n");return 0;}
    if(u->tls)return tour_tls_exchange(&ip,u->port,u->host,request,(unsigned)len,
        response,sizeof(response),&http_bytes,&http_truncated);
    http_pcb=tcp_new_ip_type(IP_GET_TYPE(&ip));http_done=0;http_bytes=0;http_truncated=0;response[0]=0;
    if(!http_pcb){print("No TCP PCB\n");return 0;}
    tcp_err(http_pcb,http_error);tcp_recv(http_pcb,http_receive);
    if(tcp_connect(http_pcb,&ip,u->port,http_connected)!=ERR_OK){tcp_abort(http_pcb);http_pcb=0;print("TCP connect failed\n");return 0;}
    uint32_t start=sys_now();while(!http_done&&!expired(start,15000))wait_tick();
    if(http_pcb){tcp_abort(http_pcb);http_pcb=0;}
    return http_done==1;
}
static int header_location(char *dst,unsigned cap) {
    const char *p=response;unsigned n=0;
    while(*p && *p!='\n')p++;
    if(*p)p++;
    while(*p && *p!='\r' && *p!='\n') {
        const char *end=p;while(*end && *end!='\n')end++;
        const char *name="location:";unsigned k=0;
        while(p+k<end && name[k] && tolower((unsigned char)p[k])==name[k])k++;
        if(!name[k]) {
            p+=k;while(p<end && (*p==' '||*p=='\t'))p++;
            while(p<end && *p!='\r') {if(n+1>=cap)return 0;dst[n++]=*p++;}
            while(n && (dst[n-1]==' '||dst[n-1]=='\t'))n--;
            dst[n]=0;return n!=0;
        }
        p=*end?end+1:end;
    }
    return 0;
}
static unsigned http_status(void) {
    const char *p=response;
    if(strncmp(p,"HTTP/",5))return 0;
    while(*p && *p!=' ' && *p!='\n')p++;
    if(*p!=' ')return 0;
    p++;
    if((unsigned)(p-response)+3>http_bytes)return 0;
    if(p[0]<'0'||p[0]>'9'||p[1]<'0'||p[1]>'9'||p[2]<'0'||p[2]>'9')return 0;
    return (p[0]-'0')*100+(p[1]-'0')*10+p[2]-'0';
}
static void http_display(void) {
    for(unsigned i=0;i<http_bytes;i++) {
        unsigned char c=response[i];
        if(c=='\n'||c=='\t'||(c>=32&&c<127))put_char(c,VGA_COLOR_WHITE);
        if((i&255u)==255u)network_poll();
    }
}
static void http_request(const char *url,const char *body) {
    static struct http_url u;
    static char next[1100], location[800];
    if(body && strlen(body)>768){print("POST body too long\n");return;}
    if(!parse_http_url(url,&u)){print("Use HOST[:PORT]/PATH or http(s):// URL\n");return;}
    for(unsigned redirects=0;;redirects++) {
        int ok=http_exchange(&u,body);
        unsigned code=http_status();
        if(ok&&!http_truncated&&!body&&(code==301||code==302||code==303||code==307||code==308)&&header_location(location,sizeof(location))) {
            if(u.tls&&!strncmp(location,"http://",7)){http_display();print("\nRefusing HTTPS downgrade\n");return;}
            if(redirects==3){http_display();print("\nHTTP redirect limit reached\n");return;}
            int n=-1;
            if(!strncmp(location,"http://",7)||!strncmp(location,"https://",8))n=snprintf(next,sizeof(next),"%s",location);
            else if(location[0]=='/'&&location[1]=='/')n=snprintf(next,sizeof(next),"%s:%s",u.tls?"https":"http",location);
            else if(location[0]=='/')n=snprintf(next,sizeof(next),"%s://%s%s",u.tls?"https":"http",u.authority,location);
            if(n<0||(unsigned)n>=sizeof(next)||!parse_http_url(next,&u)){http_display();print("\nUnsupported HTTP redirect\n");return;}
            print("Following redirect\n");continue;
        }
        http_display();
        if(!ok)print("\n[HTTP failed or timed out]\n");
        else if(http_truncated)print("\n[HTTP response truncated at 16384 bytes]\n");
        else print("\n[HTTP done]\n");
        return;
    }
}

static struct tour_http_stream http_stream_state;
static struct http_url stream_url;

static void wipe_bytes(void *p, unsigned n)
{
    volatile unsigned char *b = p;
    while (n--) *b++ = 0;
}

static int stream_exchange(const struct http_url *u, const char *json)
{
    ip_addr_t ip;
    int len, ok = 0;
    tour_http_stream_init(&http_stream_state, 0, 0);
    if (!u->tls) { print("HTTPS URL required\n"); return 0; }
    if (!resolve(u->host, &ip)) { print("DNS failed\n"); return 0; }
    if (json) len = snprintf(request, sizeof(request),
        "POST %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: TOUR/0.08\r\nAccept: application/json\r\nAccept-Encoding: identity\r\nContent-Type: application/json\r\nContent-Length: %u\r\nConnection: close\r\n\r\n%s",
        u->path, u->authority, (unsigned)strlen(json), json);
    else len = snprintf(request, sizeof(request),
        "GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: TOUR/0.08\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n",
        u->path, u->authority);
    if (len > 0 && (unsigned)len < sizeof(request))
        ok = tour_tls_stream(&ip, u->port, u->host, request, (unsigned)len, &http_stream_state);
    wipe_bytes(request, sizeof(request));
    return ok;
}

static void print_u64(uint64_t n)
{
    char b[21]; unsigned i = sizeof(b)-1;
    b[i] = 0;
    do { b[--i] = '0' + n % 10; n /= 10; } while (n);
    print(b+i);
}

static void http_stream_command(const char *url)
{
    static char next[1100], location[800];
    if (!parse_http_url(url, &stream_url) || !stream_url.tls) {
        print("Usage: httpstream https://HOST/PATH\n"); return;
    }
    for (unsigned redirects = 0;; ++redirects) {
        int ok = stream_exchange(&stream_url, 0);
        unsigned code = http_stream_state.status;
        if (ok && (code == 301 || code == 302 || code == 303 || code == 307 || code == 308)) {
            memcpy(response, http_stream_state.headers, http_stream_state.hlen + 1);
            int n = -1;
            if (redirects < 3 && header_location(location, sizeof(location))) {
                if (!strncmp(location, "https://", 8)) n = snprintf(next, sizeof(next), "%s", location);
                else if (location[0] == '/' && location[1] == '/') n = snprintf(next, sizeof(next), "https:%s", location);
                else if (location[0] == '/') n = snprintf(next, sizeof(next), "https://%s%s", stream_url.authority, location);
            }
            if (n < 0 || (unsigned)n >= sizeof(next) || !parse_http_url(next, &stream_url) || !stream_url.tls) {
                print("Unsupported or excessive HTTPS redirect\n"); return;
            }
            print("Following redirect\n"); continue;
        }
        print("HTTP status: "); print_uint(code);
        print("\nBody bytes: "); print_u64(http_stream_state.total);
        print(ok ? "\n[HTTPS stream complete]\n" : "\n[HTTPS stream incomplete]\n");
        return;
    }
}

static int webhook_space(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static int webhook_token_char(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
}

static const char *webhook_url(const char *url, struct http_url *u)
{
    static const char prefix[] = "https://discord.com";
    static const char wait[] = "?wait=true";
    const char *p = url, *end, *path, *id, *token, *tail;
    unsigned n;
    while (webhook_space((unsigned char)*p)) p++;
    end = p + strlen(p);
    while (end > p && webhook_space((unsigned char)end[-1])) end--;
    if (end > p && ((*p == '"' && end[-1] == '"') ||
                    (*p == '<' && end[-1] == '>'))) { p++; end--; }
    if ((unsigned)(end-p) < sizeof(prefix)-1 ||
        memcmp(p, prefix, sizeof(prefix)-1)) return "expected https://discord.com";
    p += sizeof(prefix)-1;
    path = p;
    if ((unsigned)(end-p) >= 14 && !memcmp(p, "/api/webhooks/", 14)) p += 14;
    else if ((unsigned)(end-p) >= 18 && !memcmp(p, "/api/v10/webhooks/", 18)) p += 18;
    else return "invalid webhook path";
    id = p;
    while (p < end && *p >= '0' && *p <= '9') p++;
    if (p == id || p == end || *p != '/') return "missing or invalid webhook ID";
    p++;
    token = p;
    while (p < end && webhook_token_char((unsigned char)*p)) p++;
    if (p == token) return "missing token";
    tail = p;
    if (p < end && *p == '/') p++;
    if (p < end) {
        n = (unsigned)(end-p);
        if (!((n == 10 && !memcmp(p, "?wait=true", 10)) ||
              (n == 11 && !memcmp(p, "?wait=false", 11))))
            return "invalid token character or unsupported URL suffix";
    }
    n = (unsigned)(tail-path);
    if (n + sizeof(wait) > sizeof(u->path)) return "URL too long";
    memset(u, 0, sizeof(*u));
    memcpy(u->host, "discord.com", sizeof("discord.com"));
    memcpy(u->authority, "discord.com", sizeof("discord.com"));
    memcpy(u->path, path, n);
    memcpy(u->path+n, wait, sizeof(wait));
    u->port = 443;
    u->tls = 1;
    return 0;
}

static void webhook_command(const char *url)
{
    static const char json[] = "{\"content\":\"hi it's tour\",\"allowed_mentions\":{\"parse\":[]}}";
    const char *error = webhook_url(url, &stream_url);
    if (error) {
        print("Webhook rejected: "); print(error); print("\n");
        wipe_bytes(&stream_url, sizeof(stream_url)); return;
    }
    int ok = stream_exchange(&stream_url, json);
    wipe_bytes(&stream_url, sizeof(stream_url));
    unsigned status = http_stream_state.status;
    wipe_bytes(&http_stream_state, sizeof(http_stream_state));
    if (ok && (status == 200 || status == 204)) print("Discord: hi it's tour sent\n");
    else {
        print("Discord not confirmed. HTTP status: "); print_uint(status);
        print("\nNot retrying POST. Check the channel before sending again.\n");
    }
}

static int network_command_raw(const char *s) {
    if(!strcmp(s,"netinfo")||!strcmp(s,"ifconfig")) {
        if(!online){print("No RTL8139; loopback only\n");return 1;}
        print(netif_is_link_up(&nic)?"tr0 link up\n":"tr0 link down\n");
        print("IP: ");show_ip4(netif_ip4_addr(&nic));print("\nMask: ");show_ip4(netif_ip4_netmask(&nic));print("\nGateway: ");show_ip4(netif_ip4_gw(&nic));
        for(unsigned i=0;i<LWIP_IPV6_NUM_ADDRESSES;i++) {
            if(ip6_addr_isvalid(netif_ip6_addr_state(&nic,i))) {
                print("\nIPv6: ");show_ip(netif_ip_addr6(&nic,i));
            }
        }
        print("\nDNS: ");show_ip(dns_getserver(0));print("\nRX: ");print_uint(received);print(" TX: ");print_uint(transmitted);print(" Drops: ");print_uint(dropped);print("\n");return 1;
    }
    if(!strcmp(s,"nettest")){looptest();return 1;}
    if(!strcmp(s,"dhcp")){if(!online)print("No NIC\n");else{dhcp_stop(&nic);ip4_addr_t z;ip4_addr_set_zero(&z);netif_set_addr(&nic,&z,&z,&z);print(dhcp_start(&nic)==ERR_OK?"DHCP started\n":"DHCP error\n");}return 1;}
    if(!strncmp(s,"ping ",5)){ping(s+5);return 1;}
    if(!strncmp(s,"nslookup ",9)){ip_addr_t ip;if(resolve(s+9,&ip)){show_ip(&ip);print("\n");}else print("DNS failed\n");return 1;}
    if(!strncmp(s,"nslookup6 ",10)){ip_addr_t ip;if(resolve_family(s+10,&ip,LWIP_DNS_ADDRTYPE_IPV6)){show_ip(&ip);print("\n");}else print("DNS AAAA failed\n");return 1;}
    if(!strcmp(s,"nethelp")){print("httpget URL - preview\nhttpstream HTTPS_URL - count full body\nwebhook HTTPS_DISCORD_URL - send hello\nnettest - UDP loopback\n");return 1;}
    if(!strncmp(s,"httpstream ",11)){http_stream_command(s+11);return 1;}
    if(!strncmp(s,"webhook ",8)){webhook_command(s+8);return 1;}
    if(!strncmp(s,"httpget ",8)){http_request(s+8,0);return 1;}
    if(!strncmp(s,"httppost ",9)){
        const char *p=s+9; char url[768]; unsigned n=0;
        while(*p && *p!=' ' && n+1<sizeof(url)) url[n++]=*p++;
        url[n]=0;
        if(*p!=' '){print("Usage: httppost HOST/PATH TEXT\n");return 1;}
        http_request(url,p+1);return 1;
    }
    return 0;
}

int network_command(const char *s) {
#ifdef TOUR_SOCKET_PREVIEW
    if(task_current_pid()!=0) return 0;
    if(!strcmp(s,"sockettest")) {
        print(tour_socket_selftest()?"BSD sockets TCP/UDP/select PASS\n":"BSD sockets FAIL\n");
        return 1;
    }
    if(!started) return 0;
#ifdef TOUR_CURL_PREVIEW
    if(!strcmp(s,"nethelp")) {print("fetch URL - download to disk\nhttpget URL - libcurl preview\nhttpstream URL - libcurl full transfer\nhttppost URL TEXT - libcurl POST\nwebhook HTTPS_DISCORD_URL - send hello\nsockettest - TCP/UDP loopback\nlegacyhttpget URL - old client\n");return 1;}
    if(!strncmp(s,"fetch ",6)){tour_fetch(s+6);return 1;}
    if(!strncmp(s,"httpget ",8)){tour_curl_transfer(s+8,0,TOUR_CURL_PREVIEW_BODY);return 1;}
    if(!strncmp(s,"httpstream ",11)){tour_curl_transfer(s+11,0,TOUR_CURL_COUNT_BODY);return 1;}
    if(!strncmp(s,"httppost ",9)){
        const char *p=s+9;char url[768];unsigned n=0;
        while(*p&&*p!=' '&&n+1<sizeof(url))url[n++]=*p++;
        url[n]=0;if(*p!=' '){print("Usage: httppost URL TEXT\n");return 1;}
        tour_curl_transfer(url,p+1,TOUR_CURL_PREVIEW_BODY);return 1;
    }
    if(!strncmp(s,"webhook ",8)) {
        const char *err=webhook_url(s+8,&stream_url);
        if(err){print("Webhook rejected: ");print(err);print("\n");wipe_bytes(&stream_url,sizeof(stream_url));return 1;}
        char url[800];int n=snprintf(url,sizeof(url),"https://discord.com%s",stream_url.path);
        wipe_bytes(&stream_url,sizeof(stream_url));
        if(n>0&&(unsigned)n<sizeof(url))tour_curl_transfer(url,"{\"content\":\"hi it's tour\",\"allowed_mentions\":{\"parse\":[]}}",TOUR_CURL_DISCORD);
        else print("Webhook URL too long\n");
        wipe_bytes(url,sizeof(url));return 1;
    }
    if(!strncmp(s,"legacyhttpget ",14)||!strncmp(s,"legacyhttpstream ",17)||!strncmp(s,"legacyhttppost ",15)||!strncmp(s,"legacywebhook ",14))s+=6;
#endif
    ++raw_active;
    LOCK_TCPIP_CORE();
    int result=network_command_raw(s);
    UNLOCK_TCPIP_CORE();
    --raw_active;
    return result;
#else
    return network_command_raw(s);
#endif
}
