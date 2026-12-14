/* SPDX-License-Identifier: MIT -- TOUR native application network ABI v1 */
#ifndef TOUR_USER_NET_H
#define TOUR_USER_NET_H
#define TOUR_NET_SYSCALL 23u
#define TOUR_NET_IPV4 4u
#define TOUR_NET_IPV6 6u
#define TOUR_NET_TCP 1u
#define TOUR_NET_UDP 2u
#define TOUR_NET_READ 1u
#define TOUR_NET_WRITE 2u
#define TOUR_NET_EXCEPTION 4u
#define TOUR_NET_MAX_IO 16384u
/* Native ABI: addresses are byte arrays, ports are host-order. No kernel pointers.
 * Return >=0 or negative lwIP errno. Sockets are nonblocking. */
enum tour_net_op { TOUR_NET_OPEN=1, TOUR_NET_CLOSE, TOUR_NET_CONNECT, TOUR_NET_BIND,
    TOUR_NET_LISTEN, TOUR_NET_ACCEPT, TOUR_NET_SEND, TOUR_NET_RECV, TOUR_NET_SENDTO,
    TOUR_NET_RECVFROM, TOUR_NET_READY, TOUR_NET_ERROR, TOUR_NET_LOCAL,
    TOUR_NET_PEER, TOUR_NET_SHUTDOWN, TOUR_NET_RESOLVE };
struct tour_net_addr {
    unsigned int family, port, scope;
    unsigned char ip[16];
};
struct tour_net_request {
    unsigned int op, handle, value, buffer, length;
    struct tour_net_addr addr;
};
#if defined(TOUR_USER_APPLICATION) && defined(__i386__)
static inline int tour_net(struct tour_net_request *req) {
    int result;
    __asm__ volatile("int $0x80" : "=a"(result) : "a"(TOUR_NET_SYSCALL), "b"(req) : "memory", "cc");
    return result;
}
static inline void tour_yield(void) {
    __asm__ volatile("int $0x80" :: "a"(22u) : "memory", "cc");
}
#endif
#endif
