/* SPDX-License-Identifier: MIT */
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/inet.h"
#include "net/socket_port/worker.h"
#include <string.h>
#include <stdio.h>

static const char test_payload[] = "TOUR socket test";
static int ready(int fd, int writing) {
    fd_set set; struct timeval tv={2,0};
    FD_ZERO(&set); FD_SET(fd,&set);
    int n=lwip_select(fd+1,writing?0:&set,writing?&set:0,0,&tv);
    return n==1 && FD_ISSET(fd,&set);
}
static int set_timeout(int fd) {
    struct timeval tv={2,0};
    return lwip_setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv))==0 &&
           lwip_setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv))==0;
}
static int tcp_test(void) {
    int server=-1, client=-1, peer=-1, ok=0, pending=0;
    const char *stage="IPv4 address resolution";
    struct sockaddr_in addr; struct addrinfo hints,*res=0;
    memset(&hints,0,sizeof(hints)); hints.ai_family=AF_INET;
    hints.ai_socktype=SOCK_STREAM; hints.ai_flags=AI_NUMERICHOST;
    if(lwip_getaddrinfo("127.0.0.1","0",&hints,&res)!=0 || !res || !res->ai_addr ||
       res->ai_addrlen<sizeof(addr)) goto done;
    memcpy(&addr,res->ai_addr,sizeof(addr));lwip_freeaddrinfo(res);res=0;
    stage="TCP socket";
    server=lwip_socket(AF_INET,SOCK_STREAM,0);client=lwip_socket(AF_INET,SOCK_STREAM,0);
    if(server<0||client<0)goto done;
    stage="TCP bind/listen";
    if(lwip_bind(server,(struct sockaddr*)&addr,sizeof(addr))<0||lwip_listen(server,1)<0)goto done;
    socklen_t len=sizeof(addr);
    if(lwip_getsockname(server,(struct sockaddr*)&addr,&len)<0)goto done;
    stage="TCP nonblocking connect";
    if(lwip_fcntl(client,F_SETFL,O_NONBLOCK)<0 || lwip_fcntl(server,F_SETFL,O_NONBLOCK)<0)goto done;
    if(lwip_connect(client,(struct sockaddr*)&addr,sizeof(addr))<0 && errno!=EINPROGRESS)goto done;
    if(!ready(client,1))goto done;
    len=sizeof(pending);
    if(lwip_getsockopt(client,SOL_SOCKET,SO_ERROR,&pending,&len)<0||pending)goto done;
    stage="TCP accept";
    if(!ready(server,0))goto done;
    peer=lwip_accept(server,0,0);if(peer<0)goto done;
    if(lwip_fcntl(client,F_SETFL,0)<0||lwip_fcntl(peer,F_SETFL,0)<0||!set_timeout(client)||!set_timeout(peer))goto done;
    stage="TCP send/receive";
    char buf[sizeof(test_payload)]; size_t sent=0,got=0;
    while(sent<sizeof(test_payload)) {
        int n=lwip_send(client,test_payload+sent,sizeof(test_payload)-sent,0);
        if(n<=0)goto done; sent+=(size_t)n;
    }
    while(got<sizeof(buf)) {
        if(!ready(peer,0))goto done;
        int n=lwip_recv(peer,buf+got,sizeof(buf)-got,0);
        if(n<=0)goto done;got+=(size_t)n;
    }
    ok=memcmp(buf,test_payload,sizeof(buf))==0;
 done:
    if(!ok)printf("Socket test failed at %s (errno %d)\n",stage,errno);
    if(res)lwip_freeaddrinfo(res);
    if(peer>=0)lwip_close(peer);
    if(client>=0)lwip_close(client);
    if(server>=0)lwip_close(server);
    return ok;
}
static int udp_test(int family,const char *host) {
    int receiver=-1,sender=-1,ok=0;
    struct sockaddr_storage addr;struct addrinfo hints,*res=0;
    memset(&hints,0,sizeof(hints));hints.ai_family=family;hints.ai_socktype=SOCK_DGRAM;hints.ai_flags=AI_NUMERICHOST;
    if(lwip_getaddrinfo(host,"0",&hints,&res)!=0||!res||!res->ai_addr)goto done;
    socklen_t len=family==AF_INET?sizeof(struct sockaddr_in):sizeof(struct sockaddr_in6);
    if(res->ai_addrlen<len)goto done;
    memcpy(&addr,res->ai_addr,len);lwip_freeaddrinfo(res);res=0;
    receiver=lwip_socket(family,SOCK_DGRAM,0);sender=lwip_socket(family,SOCK_DGRAM,0);
    if(receiver<0||sender<0||!set_timeout(receiver)||!set_timeout(sender))goto done;
    if(lwip_bind(receiver,(struct sockaddr*)&addr,len)<0||lwip_getsockname(receiver,(struct sockaddr*)&addr,&len)<0)goto done;
    if(lwip_sendto(sender,test_payload,sizeof(test_payload),0,(struct sockaddr*)&addr,len)!=(int)sizeof(test_payload))goto done;
    if(!ready(receiver,0))goto done;
    char buf[sizeof(test_payload)];
    ok=lwip_recv(receiver,buf,sizeof(buf),0)==(int)sizeof(buf)&&!memcmp(buf,test_payload,sizeof(buf));
 done:
    if(!ok)printf("UDP socket test failed for %s (errno %d)\n",host,errno);
    if(res)lwip_freeaddrinfo(res);
    if(sender>=0)lwip_close(sender);
    if(receiver>=0)lwip_close(receiver);
    return ok;
}
int tour_socket_selftest(void) {
    if(!tcp_test()) return 0;
    if(!udp_test(AF_INET,"127.0.0.1")) return 0;
    if(!udp_test(AF_INET6,"::1")) return 0;
    return 1;
}
