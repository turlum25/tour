#ifndef TOUR_HTTP_STREAM_H
#define TOUR_HTTP_STREAM_H
#include <stdint.h>
#include <stddef.h>
typedef int (*tour_body_sink)(void *, const unsigned char *, unsigned);
struct tour_http_stream {
    char headers[8192], line[1024];
    unsigned hlen, llen, status, state, chunk_cr;
    uint64_t remaining, total;
    int length_seen, chunked, complete, failed;
    tour_body_sink sink;
    void *arg;
};
void tour_http_stream_init(struct tour_http_stream *, tour_body_sink, void *);
int tour_http_stream_feed(struct tour_http_stream *, const unsigned char *, unsigned);
int tour_http_stream_end(struct tour_http_stream *, int authenticated);
#endif
