/* Scripted seam for posix_listen tests (see kit.h). */
#include <string.h>

#include "lib/io/posix_listen/tests/kit.h"

kit_t *posix_listen_kit_state(void) {
    static kit_t kit; /* function scope: no file-scope object */
    return &kit;
}

int *posix_listen_kit_token_ptr(void) {
    static int token;
    return &token;
}

static void add(int kind, int64_t a, int64_t b) {
    if (K.nev < K_EV_MAX) {
        K.ev[K.nev] = (kev_t){kind, a, b};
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

static int64_t f_socket(void *ctx) {
    chk(ctx);
    add(K_SOCKET, 0, 0);
    return next(&K.sock);
}

static int64_t f_reuse(void *ctx, int fd) {
    chk(ctx);
    add(K_REUSE, fd, 0);
    return next(&K.reuse);
}

static int64_t f_bind(void *ctx, int fd, const uint8_t ip[4], uint16_t port) {
    chk(ctx);
    add(K_BIND, fd, port);
    memcpy(K.bind_ip, ip, 4u);
    K.bind_calls++;
    return next(&K.bind);
}

static int64_t f_listen(void *ctx, int fd, int backlog) {
    chk(ctx);
    add(K_LISTEN, fd, backlog);
    return next(&K.listen);
}

static int64_t f_gsn(void *ctx, int fd, uint16_t *port) {
    chk(ctx);
    add(K_GSN, fd, 0);
    int64_t v = next(&K.gsn);
    if (v >= 0) {
        *port = (uint16_t)v;
        return 0;
    }
    return v;
}

static int64_t f_accept(void *ctx, int fd) {
    chk(ctx);
    add(K_ACCEPT, fd, 0);
    return next(&K.accept);
}

static int64_t f_recv(void *ctx, int fd, void *buf, size_t cap) {
    chk(ctx);
    add(K_RECV, fd, (int64_t)cap);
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

static int64_t f_send(void *ctx, int fd, const void *buf, size_t len) {
    chk(ctx);
    add(K_SEND, fd, (int64_t)len);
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

static int64_t f_close(void *ctx, int fd) {
    chk(ctx);
    add(K_CLOSE, fd, 0);
    return next(&K.close);
}

static int64_t f_wait(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    chk(ctx);
    add(K_WAIT, (int64_t)n, (int64_t)timeout_ms);
    K.wait_n = n < K_WAIT_FDS ? n : K_WAIT_FDS;
    for (size_t i = 0; i < K.wait_n; i++) {
        K.wait_fds[i] = fds[i];
    }
    return next(&K.wait);
}

static int64_t f_waitfd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    chk(ctx);
    add(K_WAITFD, fd, (int64_t)timeout_ms);
    K.waitfd_write = want_write;
    return next(&K.waitfd);
}

const plis_sys_t posix_listen_k_sys = {f_socket, f_reuse, f_bind, f_listen, f_gsn, f_accept, f_recv, f_send, f_close, f_wait,
                          f_waitfd};

void posix_listen_kit_set(kscript_t *s, const int64_t *v, size_t n) {
    memcpy(s->v, v, n * sizeof *v);
    s->n = n;
    s->calls = 0;
}

void posix_listen_kit_reset(void) {
    memset(&K, 0, sizeof K);
    static const int64_t lfd[] = {K_LFD};
    static const int64_t zero[] = {0};
    static const int64_t one[] = {1};
    static const int64_t port[] = {K_PORT};
    static const int64_t acc[] = {20, 21, 22, 23, 24, 25, 26, 27};
    static const int64_t big[] = {INT64_MAX};
    posix_listen_kit_set(&K.sock, lfd, 1);
    posix_listen_kit_set(&K.reuse, zero, 1);
    posix_listen_kit_set(&K.bind, zero, 1);
    posix_listen_kit_set(&K.listen, zero, 1);
    posix_listen_kit_set(&K.gsn, port, 1);
    posix_listen_kit_set(&K.accept, acc, sizeof acc / sizeof acc[0]);
    posix_listen_kit_set(&K.recv, big, 1);
    posix_listen_kit_set(&K.send, big, 1);
    posix_listen_kit_set(&K.close, zero, 1);
    posix_listen_kit_set(&K.wait, one, 1);
    posix_listen_kit_set(&K.waitfd, one, 1);
}

size_t posix_listen_kit_count(int kind) {
    size_t c = 0;
    for (size_t i = 0; i < K.nev; i++) {
        c += K.ev[i].kind == kind;
    }
    return c;
}

size_t posix_listen_kit_nth(int kind, size_t i) {
    for (size_t j = 0; j < K.nev; j++) {
        if (K.ev[j].kind == kind && i-- == 0) {
            return j;
        }
    }
    return K_EV_MAX;
}

int posix_listen_kit_matches(const int *kinds, size_t n) {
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

size_t kit_closed(int64_t *out, size_t cap) {
    size_t n = 0;
    for (size_t i = 0; i < K.nev && n < cap; i++) {
        if (K.ev[i].kind == K_CLOSE) {
            out[n++] = K.ev[i].a;
        }
    }
    return n;
}
