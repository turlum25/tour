#ifndef TOUR_TLS_H
#define TOUR_TLS_H
#include "lwip/ip_addr.h"
int tour_tls_exchange(const ip_addr_t *ip, unsigned short port, const char *host,
    const char *request, unsigned request_len, char *response, unsigned capacity,
    unsigned *received, int *truncated);
int tour_secure_random(void *dst, unsigned len);
struct tour_http_stream;
int tour_tls_stream(const ip_addr_t *, unsigned short, const char *, const char *, unsigned, struct tour_http_stream *);
#endif
