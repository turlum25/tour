/* SPDX-License-Identifier: MIT */
#include "syscalls/tour_net.h"
#include "mm/paging.h"
#include "system/task.h"
#include "net/network.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/inet.h"
#include <string.h>
#define HANDLE_COUNT 8
static struct { int pid, fd; } handles[HANDLE_COUNT];
static int lookup(unsigned int h) {
    if (!h || h > HANDLE_COUNT || handles[h-1].pid != task_current_pid() || !handles[h-1].pid) return -1;
    return handles[h-1].fd;
}
static int failure(void) { return -(errno ? errno : EIO); }
static int adopt(int fd) {
    if (fd < 0) return failure();
    if (lwip_fcntl(fd,F_SETFL,O_NONBLOCK) < 0) { int e=failure(); lwip_close(fd); return e; }
    for (unsigned i=0;i<HANDLE_COUNT;i++) if (!handles[i].pid) {
        handles[i].pid=task_current_pid(); handles[i].fd=fd; return i+1;
    }
    lwip_close(fd); return -EMFILE;
}
void tour_user_net_cleanup(int pid) {
    for (unsigned i=0;i<HANDLE_COUNT;i++) if(handles[i].pid==pid) {
        lwip_close(handles[i].fd); handles[i].pid=0;
    }
}
static int domain(unsigned family) { return family==TOUR_NET_IPV4?AF_INET:family==TOUR_NET_IPV6?AF_INET6:AF_UNSPEC; }
static socklen_t encode(const struct tour_net_addr *a,struct sockaddr_storage *s) {
    memset(s,0,sizeof(*s));
    if(a->port>65535u)return 0;
    if(a->family==TOUR_NET_IPV4) {
        struct sockaddr_in *v=(void*)s; v->sin_len=sizeof(*v);v->sin_family=AF_INET;v->sin_port=htons((u16_t)a->port);
        memcpy(&v->sin_addr,a->ip,4);return sizeof(*v);
    }
    if(a->family==TOUR_NET_IPV6) {
        struct sockaddr_in6 *v=(void*)s;v->sin6_len=sizeof(*v);v->sin6_family=AF_INET6;v->sin6_port=htons((u16_t)a->port);
        v->sin6_scope_id=a->scope;memcpy(&v->sin6_addr,a->ip,16);return sizeof(*v);
    }
    return 0;
}
static void decode(struct tour_net_addr *a,const struct sockaddr *s) {
    memset(a,0,sizeof(*a));
    if(s->sa_family==AF_INET) {
        const struct sockaddr_in *v=(const void*)s;a->family=4;a->port=ntohs(v->sin_port);memcpy(a->ip,&v->sin_addr,4);
    } else if(s->sa_family==AF_INET6) {
        const struct sockaddr_in6 *v=(const void*)s;a->family=6;a->port=ntohs(v->sin6_port);a->scope=v->sin6_scope_id;memcpy(a->ip,&v->sin6_addr,16);
    }
}
int tour_user_net_dispatch(unsigned int addr) {
    if(task_current_pid()<=0 || !paging_user_range(addr,sizeof(struct tour_net_request),1))return -EFAULT;
    struct tour_net_request *out=(void*)addr, q=*out;
    int r=-EINVAL,fd=lookup(q.handle);
    struct sockaddr_storage sa;socklen_t n=sizeof(sa);
    void *buf=(void*)q.buffer;
    network_poll();
    if(q.op==TOUR_NET_OPEN) {
        int af=domain(q.addr.family),type=q.value==TOUR_NET_TCP?SOCK_STREAM:q.value==TOUR_NET_UDP?SOCK_DGRAM:0;
        if(!af||!type)return -EINVAL;
        return adopt(lwip_socket(af,type,0));
    }
    if(q.op==TOUR_NET_RESOLVE) {
        if(!paging_user_string(q.buffer,256))return -EFAULT;
        struct addrinfo hints,*result=0;memset(&hints,0,sizeof(hints));
        hints.ai_family=domain(q.addr.family);hints.ai_socktype=SOCK_STREAM;
        if(lwip_getaddrinfo(buf,0,&hints,&result)!=0 || !result) return -EHOSTUNREACH;
        decode(&q.addr,result->ai_addr);lwip_freeaddrinfo(result);out->addr=q.addr;return 0;
    }
    if(fd<0)return -EBADF;
    switch(q.op) {
    case TOUR_NET_CLOSE:
        r=lwip_close(fd);if(!r)handles[q.handle-1].pid=0;break;
    case TOUR_NET_CONNECT: case TOUR_NET_BIND:
        n=encode(&q.addr,&sa);if(!n)return -EINVAL;
        r=q.op==TOUR_NET_CONNECT?lwip_connect(fd,(void*)&sa,n):lwip_bind(fd,(void*)&sa,n);break;
    case TOUR_NET_LISTEN:
        if(q.value>8)return -EINVAL;r=lwip_listen(fd,(int)q.value);break;
    case TOUR_NET_ACCEPT:
        r=lwip_accept(fd,(void*)&sa,&n);if(r<0)return failure();
        r=adopt(r);if(r>0){decode(&q.addr,(void*)&sa);out->addr=q.addr;}return r;
    case TOUR_NET_SEND: case TOUR_NET_RECV: case TOUR_NET_SENDTO: case TOUR_NET_RECVFROM:
        if(!q.length||q.length>TOUR_NET_MAX_IO)return -EINVAL;
        if(!paging_user_range(q.buffer,q.length,q.op==TOUR_NET_RECV||q.op==TOUR_NET_RECVFROM))return -EFAULT;
        if(q.op==TOUR_NET_SEND)r=lwip_send(fd,buf,q.length,0);
        else if(q.op==TOUR_NET_RECV)r=lwip_recv(fd,buf,q.length,0);
        else if(q.op==TOUR_NET_SENDTO){n=encode(&q.addr,&sa);if(!n)return -EINVAL;r=lwip_sendto(fd,buf,q.length,0,(void*)&sa,n);}
        else {r=lwip_recvfrom(fd,buf,q.length,0,(void*)&sa,&n);if(r>=0){decode(&q.addr,(void*)&sa);out->addr=q.addr;}}
        break;
    case TOUR_NET_READY: {
        fd_set rd,wr,ex;struct timeval tv={0,0};FD_ZERO(&rd);FD_ZERO(&wr);FD_ZERO(&ex);
        if(q.value&1)FD_SET(fd,&rd);if(q.value&2)FD_SET(fd,&wr);if(q.value&4)FD_SET(fd,&ex);
        r=lwip_select(fd+1,&rd,&wr,&ex,&tv);if(r<0)return failure();
        return (FD_ISSET(fd,&rd)?1:0)|(FD_ISSET(fd,&wr)?2:0)|(FD_ISSET(fd,&ex)?4:0);
    }
    case TOUR_NET_ERROR: {
        int e=0;n=sizeof(e);if(lwip_getsockopt(fd,SOL_SOCKET,SO_ERROR,&e,&n)<0)return failure();return e?-e:0;
    }
    case TOUR_NET_LOCAL: case TOUR_NET_PEER:
        r=q.op==TOUR_NET_LOCAL?lwip_getsockname(fd,(void*)&sa,&n):lwip_getpeername(fd,(void*)&sa,&n);
        if(!r){decode(&q.addr,(void*)&sa);out->addr=q.addr;}break;
    case TOUR_NET_SHUTDOWN:
        if(q.value>2)return -EINVAL;r=lwip_shutdown(fd,(int)q.value);break;
    default:return -ENOSYS;
    }
    return r<0?failure():r;
}
