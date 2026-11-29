#include <string.h>

#include "systems/club/root/app/tests/appfx.h"
#include "systems/club/root/clubd/tests/lisfx.h"

enum { LISTENER_FD = 3, FIRST_CONN_FD = 10, E_AGAIN = 11, E_BADF = 9, BOUND_PORT = 18080 };

static lisfx_conn_t g_conns[LISFX_CONNS];
static size_t g_n_conns;
static size_t g_next;
static plis_t g_lis;
static bool g_broken;
static uint32_t g_waits[LISFX_WAITS];
static size_t g_n_waits;
static char g_lines[LISFX_LINES][LISFX_LINE];
static bool g_errors[LISFX_LINES];
static size_t g_n_lines;

static lisfx_conn_t *conn_of(int fd) {
    size_t i = (size_t)(fd - FIRST_CONN_FD);
    return fd >= FIRST_CONN_FD && i < g_n_conns ? &g_conns[i] : NULL;
}

static int64_t sys_socket(void *ctx) {
    (void)ctx;
    return LISTENER_FD;
}

static int64_t sys_zero_fd(void *ctx, int fd) {
    (void)ctx;
    (void)fd;
    return 0;
}

static int64_t sys_bind(void *ctx, int fd, const uint8_t ip[4], uint16_t port) {
    (void)ctx;
    (void)fd;
    (void)port;
    return ip[0] == 127 && ip[3] == 1 ? 0 : -E_BADF;
}

static int64_t sys_listen(void *ctx, int fd, int backlog) {
    (void)ctx;
    (void)fd;
    (void)backlog;
    return 0;
}

static int64_t sys_getsockname(void *ctx, int fd, uint16_t *port) {
    (void)ctx;
    (void)fd;
    *port = BOUND_PORT;
    return 0;
}

static bool due(void) {
    return g_next < g_n_conns && g_conns[g_next].arrive_ms <= fx_mono_now();
}

static int64_t sys_accept(void *ctx, int fd) {
    (void)ctx;
    (void)fd;
    if (!due()) {
        return -E_AGAIN;
    }
    g_conns[g_next].accepted = true;
    return FIRST_CONN_FD + (int64_t)g_next++;
}

static int64_t sys_recv(void *ctx, int fd, void *buf, size_t cap) {
    lisfx_conn_t *c = conn_of(fd);
    size_t n;
    (void)ctx;
    if (c == NULL) {
        return -E_BADF;
    }
    n = c->len - c->sent < cap ? c->len - c->sent : cap;
    memcpy(buf, c->request + c->sent, n);
    c->sent += n;
    return (int64_t)n;
}

static int64_t sys_send(void *ctx, int fd, const void *buf, size_t len) {
    lisfx_conn_t *c = conn_of(fd);
    size_t room;
    (void)ctx;
    if (c == NULL) {
        return -E_BADF;
    }
    room = LISFX_REPLY - c->reply_len;
    len = len < room ? len : room;
    memcpy(c->reply + c->reply_len, buf, len);
    c->reply_len += len;
    return len == 0 ? -E_BADF : (int64_t)len;
}

static int64_t sys_close(void *ctx, int fd) {
    lisfx_conn_t *c = conn_of(fd);
    (void)ctx;
    if (c != NULL) {
        c->closed = true;
    }
    return 0;
}

static int64_t sys_wait_readable(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    uint64_t now = fx_mono_now();
    (void)ctx;
    (void)fds;
    (void)n;
    if (g_n_waits < LISFX_WAITS) {
        g_waits[g_n_waits] = timeout_ms;
    }
    g_n_waits++;
    if (g_broken) {
        return -E_BADF;
    }
    if (due()) {
        return 1;
    }
    if (g_next < g_n_conns && g_conns[g_next].arrive_ms <= now + timeout_ms) {
        fx_advance(g_conns[g_next].arrive_ms - now);
        return 1;
    }
    fx_advance(timeout_ms);
    return 0;
}

static int64_t sys_wait_fd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    (void)fd;
    (void)want_write;
    (void)timeout_ms;
    return 1;
}

static const plis_sys_t k_sys = {sys_socket, sys_zero_fd, sys_bind,  sys_listen,        sys_getsockname, sys_accept,
                                 sys_recv,   sys_send,    sys_close, sys_wait_readable, sys_wait_fd};

void lisfx_reset(void) {
    uint16_t port = 0;
    memset(g_conns, 0, sizeof g_conns);
    g_n_conns = 0;
    g_next = 0;
    g_broken = false;
    g_n_waits = 0;
    g_n_lines = 0;
    if (plis_init(&g_lis, &k_sys, NULL)) {
        (void)plis_listen(&g_lis, &port);
    }
}

plis_t *lisfx_listener(void) {
    return &g_lis;
}

void lisfx_break(void) {
    g_broken = true;
}

lisfx_conn_t *lisfx_arrive(uint64_t at_ms, const char *raw) {
    lisfx_conn_t *c;
    size_t n = strlen(raw);
    if (g_n_conns >= LISFX_CONNS || n > sizeof g_conns[0].request) {
        return NULL;
    }
    c = &g_conns[g_n_conns++];
    memcpy(c->request, raw, n);
    c->len = n;
    c->arrive_ms = at_ms;
    return c;
}

size_t lisfx_waits(void) {
    return g_n_waits;
}

uint32_t lisfx_wait_asked(size_t i) {
    return i < LISFX_WAITS ? g_waits[i] : UINT32_MAX;
}

static void say(void *ctx, bool error, core_str_t text) {
    size_t n = text.len < LISFX_LINE - 1u ? text.len : LISFX_LINE - 1u;
    (void)ctx;
    if (g_n_lines < LISFX_LINES) {
        memset(g_lines[g_n_lines], 0, LISFX_LINE);
        memcpy(g_lines[g_n_lines], text.ptr, n);
        g_errors[g_n_lines] = error;
        g_n_lines++;
    }
}

clubd_say_t lisfx_say(void) {
    return (clubd_say_t){NULL, say};
}

size_t lisfx_lines(void) {
    return g_n_lines;
}

const char *lisfx_line(size_t i) {
    return i < g_n_lines ? g_lines[i] : "";
}

bool lisfx_line_was_error(size_t i) {
    return i < g_n_lines && g_errors[i];
}

bool lisfx_said(const char *text) {
    for (size_t i = 0; i < g_n_lines; i++) {
        if (strcmp(g_lines[i], text) == 0) {
            return true;
        }
    }
    return false;
}

size_t lisfx_lines_other_than(const char *prefix) {
    size_t n = 0;
    for (size_t i = 0; i < g_n_lines; i++) {
        n += strncmp(g_lines[i], prefix, strlen(prefix)) == 0 ? 0u : 1u;
    }
    return n;
}

unsigned lisfx_status(const lisfx_conn_t *c) {
    return fx_status((core_str_t){c->reply, c->reply_len});
}
