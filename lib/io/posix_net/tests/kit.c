/* Scripted seam for posix_net tests (see kit.h). */
#include <errno.h>
#include <string.h>

#include "lib/io/posix_net/tests/kit.h"

static kit_t g_kit;
static int g_token;

kit_t *kit_state(void) {
    return &g_kit;
}

int *kit_token_ptr(void) {
    return &g_token;
}

static void add(int kind, int64_t a, int64_t b, int64_t c) {
    if (K.nev < K_EV_MAX) {
        K.ev[K.nev] = (kev_t){kind, a, b, c};
        K.nev++;
    }
}

static int64_t next(kscript_t *s) {
    size_t i = s->calls < s->n ? s->calls : s->n - 1u;
    s->calls++;
    return s->v[i];
}

static void chk(void *ctx) {
    if (ctx != &k_token) {
        K.bad_ctx++;
    }
}

static int64_t f_resolve(void *ctx, const char *host, pnet_addr_t *out, size_t cap, size_t *n) {
    chk(ctx);
    add(K_RESOLVE, (int64_t)cap, 0, 0);
    K.resolve_calls++;
    strncpy(K.host, host, sizeof K.host - 1u);
    if (K.resolve_rc < 0) {
        return K.resolve_rc;
    }
    for (size_t i = 0; i < K.naddrs && i < cap; i++) {
        out[i] = K.addrs[i];
    }
    *n = K.naddrs;
    return 0;
}

static int64_t f_socket(void *ctx, uint8_t family) {
    chk(ctx);
    add(K_SOCKET, family, 0, 0);
    return next(&K.sock);
}

static int64_t f_connect(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port) {
    chk(ctx);
    add(K_CONNECT, fd, port, 0);
    if (K.nconn < 8) {
        K.conn_addr[K.nconn] = *addr;
        K.conn_port[K.nconn] = port;
        K.nconn++;
    }
    K.t += K.conn_adv;
    return next(&K.conn);
}

static int64_t f_soerr(void *ctx, int fd) {
    chk(ctx);
    add(K_SOERR, fd, 0, 0);
    return next(&K.soerr);
}

static int64_t f_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms) {
    chk(ctx);
    add(K_POLL, fd, events, timeout_ms);
    size_t i = K.poll.calls < K.poll.n ? K.poll.calls : K.poll.n - 1u;
    int64_t rc = next(&K.poll);
    if (rc == 0 && timeout_ms > 0) {
        K.t += (uint64_t)timeout_ms;
    } else {
        K.t += K.poll_adv[i];
    }
    return rc;
}

static int64_t f_send(void *ctx, int fd, const void *buf, size_t len) {
    chk(ctx);
    add(K_SEND, fd, (int64_t)len, 0);
    int64_t v = next(&K.send);
    if (v < 0) {
        return v;
    }
    size_t n = (uint64_t)v < len ? (size_t)v : len;
    if (K.nsent + n <= K_CAP_MAX) {
        memcpy(K.sent + K.nsent, buf, n);
        K.nsent += n;
    }
    return (int64_t)n;
}

static int64_t f_recv(void *ctx, int fd, void *buf, size_t cap) {
    chk(ctx);
    add(K_RECV, fd, (int64_t)cap, 0);
    int64_t v = next(&K.recv);
    if (v <= 0) {
        return v;
    }
    size_t n = (uint64_t)v < cap ? (size_t)v : cap;
    for (size_t i = 0; i < n; i++) {
        ((unsigned char *)buf)[i] = K.next_byte++;
    }
    return (int64_t)n;
}

static int64_t f_close(void *ctx, int fd) {
    chk(ctx);
    add(K_CLOSE, fd, 0, 0);
    return K.close_rc;
}

static uint64_t f_now(void *ctx) {
    chk(ctx);
    add(K_NOW, 0, 0, 0);
    return K.t;
}

const pnet_sys_t k_sys = {f_resolve, f_socket, f_connect, f_soerr, f_poll, f_send, f_recv, f_close, f_now};

void kit_set(kscript_t *s, const int64_t *v, size_t n) {
    memcpy(s->v, v, n * sizeof *v);
    s->n = n;
    s->calls = 0;
}

pnet_addr_t kit_v4(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    pnet_addr_t x;
    memset(&x, 0, sizeof x);
    x.family = PNET_V4;
    x.ip[0] = a;
    x.ip[1] = b;
    x.ip[2] = c;
    x.ip[3] = d;
    return x;
}

pnet_addr_t kit_v6_last(uint8_t last) {
    pnet_addr_t x;
    memset(&x, 0, sizeof x);
    x.family = PNET_V6;
    x.ip[0] = 0x20;
    x.ip[1] = 0x01;
    x.ip[2] = 0x0d;
    x.ip[3] = 0xb8;
    x.ip[15] = last;
    return x;
}

void posix_net_kit_reset(void) {
    memset(&K, 0, sizeof K);
    K.t = K_T0;
    K.addrs[0] = kit_v4(192, 0, 2, 1);
    K.naddrs = 1;
    static const int64_t fd1[] = {K_FD};
    static const int64_t zero[] = {0};
    static const int64_t big[] = {INT64_MAX};
    static const int64_t ready[] = {1};
    kit_set(&K.sock, fd1, 1);
    kit_set(&K.conn, zero, 1);
    kit_set(&K.soerr, zero, 1);
    kit_set(&K.poll, ready, 1);
    kit_set(&K.send, big, 1);
    kit_set(&K.recv, big, 1);
}

size_t posix_net_kit_count(int kind) {
    size_t c = 0;
    for (size_t i = 0; i < K.nev; i++) {
        c += K.ev[i].kind == kind;
    }
    return c;
}

size_t kit_nth(int kind, size_t i) {
    for (size_t j = 0; j < K.nev; j++) {
        if (K.ev[j].kind == kind && i-- == 0) {
            return j;
        }
    }
    return K_EV_MAX;
}

int kit_matches(const int *kinds, size_t n) {
    if (n != K.nev) {
        return 0;
    }
    for (size_t i = 0; i < n; i++) {
        if (K.ev[i].kind != kinds[i]) {
            return 0;
        }
    }
    return 1;
}

core_str_t kit_str(const char *c) {
    return core_str_from_cstr(c);
}
