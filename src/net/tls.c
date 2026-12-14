#include "kernel.h"
#include "net/network.h"
#include "net/tls.h"
#include "net/http_stream.h"
#include "lwip/altcp.h"
#include "lwip/tcp.h"
#include "lwip/altcp_tls.h"
#include "lwip/sys.h"
#include "lwip/pbuf.h"
#include "mbedtls/ssl.h"
#include "psa/crypto.h"
#define TOUR_TLS_ROOTS_DEFINE
#include "tls_roots.h"

// TOUR ALTCP v6
#define TLS_TIMEOUT 60000u
extern unsigned int sys_rtc_unix_time(void);

static int header_is(const char *p, unsigned n, const char *name)
{
    unsigned i = 0;
    while (i < n && name[i] && tolower((unsigned char)p[i]) == name[i]) ++i;
    return i == n && name[i] == 0;
}

static int http_line(const char *p, unsigned n, unsigned start, unsigned *end)
{
    for (unsigned i = start; i < n; ++i) {
        if (p[i] == '\r') {
            if (i + 1 == n) return 0;
            if (p[i+1] != '\n') return -1;
            *end = i; return 1;
        }
        if (p[i] == '\n' || p[i] == 0) return -1;
    }
    return 0;
}

static int http_chunked_complete(const char *p, unsigned n, unsigned i)
{
    for (;;) {
        unsigned end, j, size = 0;
        int r = http_line(p, n, i, &end);
        if (r != 1) return r;
        j = i;
        while (j < end) {
            unsigned char c = p[j]; unsigned v;
            if (c >= '0' && c <= '9') v = c - '0';
            else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
            else break;
            if (size > (0xffffffffu-v)/16u) return -1;
            size = size*16u+v; ++j;
        }
        if (j == i || (j < end && p[j] != ';')) return -1;
        i = end+2;
        if (!size) {
            for (;;) {
                r = http_line(p, n, i, &end);
                if (r != 1) return r;
                if (end == i) return end+2 == n ? 1 : -1;
                unsigned k = i;
                while (k < end && p[k] != ':') ++k;
                if (k == i || k == end) return -1;
                i = end+2;
            }
        }
        if (size > n-i || n-i-size < 2) return 0;
        i += size;
        if (p[i] != '\r' || p[i+1] != '\n') return -1;
        i += 2;
    }
}

// dont wait for the server to disconnect if we already got the whole thing
static int http_frame_complete(const char *p, unsigned n)
{
    unsigned i = 0, end, length = 0;
    int have_length = 0, chunked = 0;
    if (n < 13) return 0;
    if (memcmp(p, "HTTP/1.0 ", 9) && memcmp(p, "HTTP/1.1 ", 9)) return -1;
    if (p[9] < '2' || p[9] > '5' || p[10] < '0' || p[10] > '9' ||
        p[11] < '0' || p[11] > '9' || (p[12] != ' ' && p[12] != '\r')) return -1;
    unsigned status = (p[9]-'0')*100 + (p[10]-'0')*10 + p[11]-'0';
    int r = http_line(p, n, i, &end);
    if (r != 1) return r;
    i = end+2;
    for (;;) {
        r = http_line(p, n, i, &end);
        if (r != 1) return r;
        if (end == i) {
            unsigned body = n-i-2;
            if (have_length && chunked) return -1;
            if (status == 204 || status == 304) return body ? -1 : 1;
            if (chunked) return http_chunked_complete(p, n, i+2);
            if (have_length) return body == length ? 1 : (body < length ? 0 : -1);
            return 2;
        }
        unsigned colon = i;
        while (colon < end && p[colon] != ':') {
            unsigned char c = p[colon];
            if (!isalnum(c) && c != '-' && c != '_') return -1;
            ++colon;
        }
        if (colon == i || colon == end) return -1;
        unsigned a = colon+1, b = end;
        while (a < b && (p[a] == ' ' || p[a] == '\t')) ++a;
        while (b > a && (p[b-1] == ' ' || p[b-1] == '\t')) --b;
        if (header_is(p+i, colon-i, "transfer-encoding")) {
            if (chunked || have_length || !header_is(p+a, b-a, "chunked")) return -1;
            chunked = 1;
        }
        if (header_is(p+i, colon-i, "content-length")) {
            if (have_length || chunked || a == b) return -1;
            have_length = 1;
            while (a < b) {
                unsigned char c = p[a++];
                if (c < '0' || c > '9') return -1;
                unsigned digit = c-'0';
                if (length > (0xffffffffu-digit)/10u) return -1;
                length = length*10u+digit;
            }
        }
        i = end+2;
    }
}


static struct {
    struct altcp_pcb *pcb;
    char *response;
    struct tour_http_stream *stream;
    unsigned activity;
    const char *request;
    unsigned request_len, sent;
    int ssl_read_error, write_attempted;
    const char *version;
    unsigned cap, received;
    int connected, eof, authenticated_eof, failed, truncated, frame;
    err_t error;
} x;

void tour_altcp_close_notify(struct altcp_pcb *pcb)
{
    if (pcb == x.pcb) x.authenticated_eof = 1;
}

void tour_altcp_read_error(struct altcp_pcb *pcb, int rc)
{
    if (pcb == x.pcb) x.ssl_read_error = rc;
}

static void tls_error(void *arg, err_t e)
{
    (void)arg;
    x.error = e;
    x.failed = 1;
    x.pcb = 0;
}

static err_t tls_connected(void *arg, struct altcp_pcb *pcb, err_t e)
{
    (void)arg;
    if (e != ERR_OK) { x.error = e; x.failed = 1; return ERR_OK; }
    mbedtls_ssl_context *ssl = altcp_tls_context(pcb);
    if (!ssl || mbedtls_ssl_get_verify_result(ssl) || !mbedtls_ssl_get_peer_cert(ssl)) {
        x.failed = 1;
        x.error = ERR_VAL;
        return ERR_OK;
    }
    x.connected = 1;
    x.version = mbedtls_ssl_get_version(ssl);
    // send the fucking request before we go back to polling
    x.write_attempted = 1;
    e = altcp_write(pcb, x.request, (u16_t)x.request_len, TCP_WRITE_FLAG_COPY);
    if (e != ERR_OK) { x.error = e; x.failed = 1; return ERR_OK; }
    x.sent = x.request_len;
    e = altcp_output(pcb);
    if (e != ERR_OK) { x.error = e; x.failed = 1; }
    return ERR_OK;
}

static err_t tls_recv(void *arg, struct altcp_pcb *pcb, struct pbuf *p, err_t e)
{
    (void)arg;
    if (!p) { x.eof = 1; if (e != ERR_OK) { x.error = e; x.failed = 1; } return ERR_OK; }
    unsigned n = p->tot_len;
    if (e != ERR_OK) { x.error = e; x.failed = 1; pbuf_free(p); return ERR_OK; }
    x.activity = sys_now();
    if (x.stream) {
        for (struct pbuf *q = p; q; q = q->next) {
            if (!tour_http_stream_feed(x.stream, q->payload, q->len)) {
                x.failed = 1; x.error = ERR_VAL; break;
            }
        }
        pbuf_free(p);
        altcp_recved(pcb, (u16_t)n);
        return ERR_OK;
    }
    unsigned room = x.cap - 1 - x.received;
    unsigned take = n < room ? n : room;
    if (take && pbuf_copy_partial(p, x.response + x.received, (u16_t)take, 0) != take) {
        x.failed = 1; x.error = ERR_BUF;
    } else {
        x.received += take;
        x.response[x.received] = 0;
        if (n > room) x.truncated = 1;
    }
    pbuf_free(p);
    altcp_recved(pcb, (u16_t)n);
    return ERR_OK;
}

static err_t tls_poll(void *arg, struct altcp_pcb *pcb)
{
    (void)arg; (void)pcb;
    return ERR_OK;
}

static int expired(uint32_t start)
{
    return (uint32_t)(sys_now() - start) >= TLS_TIMEOUT;
}

static void finish(int graceful)
{
    struct altcp_pcb *pcb = x.pcb;
    x.pcb = 0;
    if (!pcb) return;
    altcp_arg(pcb, 0);
    altcp_recv(pcb, 0);
    altcp_err(pcb, 0);
    altcp_sent(pcb, 0);
    altcp_poll(pcb, 0, 0);
    if (!graceful || altcp_close(pcb) != ERR_OK) altcp_abort(pcb);
}

static int tour_tls_exchange_once(const ip_addr_t *ip, unsigned short port, const char *host,
    const char *request, unsigned request_len, char *response, unsigned capacity,
    unsigned *received, int *truncated, struct tour_http_stream *stream)
{
    struct altcp_tls_config *config = 0;
    unsigned char probe[32];
    ip_addr_t literal;
    int ok = 0, rc = 0;
    const char *phase = "setup";
    uint32_t start;
    *received = 0; *truncated = 0;
    if (capacity < 2 || !request_len || request_len > 65535u) return 0;
    response[0] = 0;
    if (ipaddr_aton(host, &literal)) { print("TLS requires a DNS hostname for verification\n"); return 0; }
    uint32_t now = sys_rtc_unix_time();
    if (now < 1704067200u || now > 4102444800u) { print("TLS: invalid RTC time\n"); return 0; }
    int seeded = tour_secure_random(probe, sizeof(probe));
    for (volatile unsigned char *p = probe; p < probe + sizeof(probe); ++p) *p = 0;
    if (!seeded) { print("TLS: secure entropy unavailable\n"); return 0; }
    memset(&x, 0, sizeof(x));
    x.response = response; x.cap = capacity; x.stream = stream;
    x.request = request; x.request_len = request_len;
    if ((rc = psa_crypto_init()) != PSA_SUCCESS) goto done;
    config = altcp_tls_create_config_client(tour_ca_bundle, sizeof(tour_ca_bundle));
    if (!config) { rc = ERR_MEM; goto done; }
    x.pcb = altcp_tls_new(config, IP_GET_TYPE(ip));
    if (!x.pcb) { rc = ERR_MEM; goto done; }
    mbedtls_ssl_context *ssl = altcp_tls_context(x.pcb);
    if (!ssl) { rc = ERR_VAL; goto done; }
    // dont trust random fucking certificates
    if ((rc = mbedtls_ssl_set_hostname(ssl, host)) != 0) goto done;
    altcp_recv(x.pcb, tls_recv);
    altcp_err(x.pcb, tls_error);
    altcp_poll(x.pcb, tls_poll, 2);
    phase = "connect/handshake";
    start = sys_now();
    rc = altcp_connect(x.pcb, ip, port, tls_connected);
    if (rc != ERR_OK) goto done;
    while (!x.connected && !x.failed && !x.eof && !expired(start)) network_poll();
    if (!x.connected) goto done;
    phase = x.sent == request_len ? "HTTP read" : "HTTP write";
    if (x.sent != request_len) goto done;
    start = sys_now();
    x.activity = start;
    for (;;) {
        if (stream) {
            if (stream->failed) break;
            if (stream->complete) { ok = 1; break; }
            if (x.authenticated_eof && tour_http_stream_end(stream, 1)) { ok = 1; break; }
            if (x.failed || x.eof || !x.pcb || expired(x.activity)) break;
            network_poll();
            continue;
        }
        x.frame = http_frame_complete(response, x.received);
        if (x.frame < 0) break;
        if (x.frame == 1 && !x.truncated) { ok = 1; break; }
        if (x.truncated || x.received == capacity - 1) {
            if (x.frame == 0 || x.frame == 2) { x.truncated = 1; ok = 1; }
            break;
        }
        if (x.failed) break;
        if (x.authenticated_eof && x.frame == 2) { ok = 1; break; }
        if (x.eof || !x.pcb || expired(start)) break;
        network_poll();
    }
 done:
    *received = x.received; *truncated = x.truncated;
    response[*received] = 0;
    if (x.connected) {
        print("ALTCP TLS negotiated: "); print(x.version ? x.version : "unknown"); print("\n");
        print("HTTP request bytes queued: "); print_uint(x.sent); print("\n");
    }
    if (!ok) {
        print("Mbed TLS read error: "); print_hex((unsigned)x.ssl_read_error); print("\n");
        print("ALTCP phase: "); print(phase); print("\n");
        print("ALTCP error: "); print_hex((unsigned)rc); print(" TCP: "); print_hex((unsigned)x.error); print("\n");
        print("HTTP bytes received: "); print_uint(*received); print("\n");
    }
    int retryable = !ok && x.connected && !x.received && (!stream || !stream->hlen) && !strcmp(phase, "HTTP read");
    finish(ok && !*truncated);
    if (config) altcp_tls_free_config(config);
    memset(&x, 0, sizeof(x));
    return ok ? 1 : (retryable ? -1 : 0);
}

int tour_tls_exchange(const ip_addr_t *ip, unsigned short port, const char *host,
    const char *request, unsigned request_len, char *response, unsigned capacity,
    unsigned *received, int *truncated)
{
    int r = tour_tls_exchange_once(ip, port, host, request, request_len,
        response, capacity, received, truncated, 0);
    // dont resend a fucking post if we dont know if it went through
    if (r == -1 && request_len >= 4 && !memcmp(request, "GET ", 4)) {
        print("HTTPS: retrying empty response on a new connection\n");
        r = tour_tls_exchange_once(ip, port, host, request, request_len,
            response, capacity, received, truncated, 0);
    }
    return r == 1;
}

int tour_tls_stream(const ip_addr_t *ip, unsigned short port, const char *host,
    const char *request, unsigned request_len, struct tour_http_stream *stream)
{
    char scratch[2];
    unsigned received; int truncated;
    int rc = tour_tls_exchange_once(ip, port, host, request, request_len,
        scratch, sizeof(scratch), &received, &truncated, stream);
    // dont send the same fucking post twice
    if (rc == -1 && request_len >= 4 && !memcmp(request, "GET ", 4)) {
        tour_body_sink sink = stream->sink;
        void *arg = stream->arg;
        tour_http_stream_init(stream, sink, arg);
        print("HTTPS: retrying empty response on a new connection\n");
        rc = tour_tls_exchange_once(ip, port, host, request, request_len,
            scratch, sizeof(scratch), &received, &truncated, stream);
    }
    return rc == 1;
}
