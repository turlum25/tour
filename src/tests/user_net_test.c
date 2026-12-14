/* SPDX-License-Identifier: MIT -- actual ring-3 test, no libc required. */
#define TOUR_USER_APPLICATION
#include "../syscalls/tour_net.h"
static int sc(unsigned n,unsigned b) { int r; __asm__ volatile("int $0x80":"=a"(r):"a"(n),"b"(b):"memory","cc");return r; }
static void say(const char *s){sc(1,(unsigned)s);}
static void finish(int result) {sc(5,(unsigned)result);for(;;)tour_yield();}
static void fail(const char *s) {say("usernettest FAIL: ");say(s);say("\n");finish(1);}
static struct tour_net_request q;
static char msg[]="TOUR ring 3";
static char buf[sizeof(msg)];
static void reset(unsigned op,unsigned handle){unsigned *p=(unsigned*)&q;for(unsigned i=0;i<sizeof(q)/4;i++)p[i]=0;q.op=op;q.handle=handle;}
static int open_socket(unsigned family,unsigned type){reset(TOUR_NET_OPEN,0);q.addr.family=family;q.value=type;return tour_net(&q);}
static int ready(unsigned h,unsigned mask){unsigned start=(unsigned)sc(18,0);do{reset(TOUR_NET_READY,h);q.value=mask;int r=tour_net(&q);if(r<0) return 0;if((unsigned)r&mask)return 1;tour_yield();}while((unsigned)sc(18,0)-start<5000);return 0;}
static void addr(unsigned family){q.addr.family=family;if(family==4)q.addr.ip[0]=127,q.addr.ip[3]=1;else q.addr.ip[15]=1;}
static void close_socket(unsigned h){reset(TOUR_NET_CLOSE,h);if(tour_net(&q))fail("close");}
static void udp(unsigned family){
 int a=open_socket(family,TOUR_NET_UDP),b=open_socket(family,TOUR_NET_UDP);if(a<=0||b<=0)fail("UDP open");
 reset(TOUR_NET_BIND,a);addr(family);if(tour_net(&q))fail("UDP bind");
 reset(TOUR_NET_LOCAL,a);if(tour_net(&q)||!q.addr.port)fail("UDP local address");
 q.op=TOUR_NET_SENDTO;q.handle=b;q.buffer=(unsigned)msg;q.length=sizeof(msg);if(tour_net(&q)!=sizeof(msg))fail("UDP sendto");
 if(!ready(a,TOUR_NET_READ))fail("UDP ready");
 reset(TOUR_NET_RECVFROM,a);q.buffer=(unsigned)buf;q.length=sizeof(buf);if(tour_net(&q)!=sizeof(buf))fail("UDP recvfrom");
 for(unsigned i=0;i<sizeof(buf);i++)if(buf[i]!=msg[i])fail("UDP bytes");
 close_socket(a);close_socket(b);
}
void _start(void){
 if(sc(1,0x100000u)!=-14 || sc(23,0x100000u)!=-14)fail("kernel address accepted");
 if(sc(23,0xbffffff0u)!=-14)fail("cross-boundary address accepted");
 if(sc(23,0x90000000u)!=-14)fail("unmapped address accepted");
 reset(TOUR_NET_CLOSE,123);if(tour_net(&q)!=-9)fail("invalid handle");
 udp(4);say("Ring 3 IPv4 UDP PASS\n");udp(6);say("Ring 3 IPv6 UDP PASS\n");
 int listener=open_socket(4,TOUR_NET_TCP),client=open_socket(4,TOUR_NET_TCP);if(listener<=0||client<=0)fail("TCP open");
 reset(TOUR_NET_BIND,listener);addr(4);if(tour_net(&q))fail("TCP bind");
 reset(TOUR_NET_LISTEN,listener);q.value=1;if(tour_net(&q))fail("listen");
 reset(TOUR_NET_LOCAL,listener);if(tour_net(&q))fail("TCP local address");q.op=TOUR_NET_CONNECT;q.handle=client;int r=tour_net(&q);if(r!=0&&r!=-115&&r!=-11)fail("connect");
 if(!ready(client,TOUR_NET_WRITE)||!ready(listener,TOUR_NET_READ))fail("TCP ready");
 reset(TOUR_NET_ERROR,client);if(tour_net(&q))fail("TCP connect error");
 reset(TOUR_NET_ACCEPT,listener);int peer=tour_net(&q);if(peer<=0)fail("accept");
 reset(TOUR_NET_SEND,client);q.buffer=0x100000;q.length=1;if(tour_net(&q)!=-14)fail("send kernel buffer");
 q.buffer=(unsigned)msg;q.length=sizeof(msg);if(tour_net(&q)!=sizeof(msg))fail("TCP send");
 if(!ready(peer,TOUR_NET_READ))fail("TCP read ready");
 reset(TOUR_NET_RECV,peer);q.buffer=(unsigned)buf;q.length=sizeof(buf);unsigned got=0;
 while(got<sizeof(buf)){q.buffer=(unsigned)buf+got;q.length=sizeof(buf)-got;r=tour_net(&q);if(r<=0)fail("TCP recv");got+=(unsigned)r;}
 for(unsigned i=0;i<sizeof(buf);i++)if(buf[i]!=msg[i])fail("TCP bytes");
 close_socket(peer);close_socket(client);close_socket(listener);
 say("Ring 3 TCP and pointer checks PASS\n");
 reset(TOUR_NET_RESOLVE,0);q.addr.family=4;q.buffer=(unsigned)"example.com";
 if(!tour_net(&q)&&q.addr.family==4)say("Ring 3 DNS PASS\n");else say("Ring 3 DNS unavailable (check external network)\n");
 say("usernettest PASS\n");finish(0);
}
