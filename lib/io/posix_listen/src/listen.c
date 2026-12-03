/* posix_listen: a loopback-only non-blocking TCP listener over a const seam (see posix_listen.h). */
#include <errno.h>

#include "lib/io/posix_listen/posix_listen.h"

static bool seam_complete(const plis_sys_t *s) {
    return s->socket != NULL && s->reuse_addr != NULL && s->bind != NULL && s->listen != NULL &&
           s->getsockname != NULL && s->accept != NULL && s->recv != NULL && s->send != NULL && s->close != NULL &&
           s->wait_readable != NULL && s->wait_fd != NULL;
}

static void reset(plis_t *p) {
    p->lfd = -1;
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        p->fd[i] = -1;
    }
}

bool plis_init(plis_t *p, const plis_sys_t *sys, void *sys_ctx) {
    if (p == NULL || sys == NULL || !seam_complete(sys)) {
        return false;
    }
    p->sys = sys;
    p->sys_ctx = sys_ctx;
    reset(p);
    return true;
}

bool plis_init_real(plis_t *p) { return plis_init(p, &plis_sys_libc, NULL); }

bool plis_is_listening(const plis_t *p) { return p != NULL && p->lfd >= 0; }

bool plis_conn_open(const plis_t *p, uint32_t conn) { return p != NULL && conn < PLIS_MAX_CONN && p->fd[conn] >= 0; }

/* Map a negative seam result: AGAIN for -EAGAIN/-EINTR, NET otherwise. */
static plis_rc_t map_err(int64_t r) { return (r == -(int64_t)EAGAIN || r == -(int64_t)EINTR) ? PLIS_AGAIN : PLIS_NET; }

/* The steps after socket. The result is OK, INUSE (bind said -EADDRINUSE for a fixed port) or NET; *bound is set on OK. */
static plis_rc_t listen_steps(plis_t *p, int f, uint16_t want, uint16_t *bound) {
    static const uint8_t lo[4] = {127u, 0u, 0u, 1u};
    if (p->sys->reuse_addr(p->sys_ctx, f) < 0) {
        return PLIS_NET;
    }
    int64_t b = p->sys->bind(p->sys_ctx, f, lo, want);
    if (b == -(int64_t)EADDRINUSE && want != 0u) {
        return PLIS_INUSE;
    }
    if (b < 0 || p->sys->listen(p->sys_ctx, f, PLIS_BACKLOG) < 0 || p->sys->getsockname(p->sys_ctx, f, bound) < 0 ||
        *bound == 0u || (want != 0u && *bound != want)) {
        return PLIS_NET;
    }
    return PLIS_OK;
}

plis_rc_t plis_listen(plis_t *p, uint16_t *port) {
    if (p == NULL || port == NULL || p->lfd >= 0) {
        return PLIS_ARG;
    }
    int64_t fd = p->sys->socket(p->sys_ctx);
    if (fd < 0) {
        return PLIS_NET;
    }
    int f = (int)fd;
    uint16_t bound = 0u;
    plis_rc_t rc = listen_steps(p, f, *port, &bound);
    if (rc != PLIS_OK) {
        (void)p->sys->close(p->sys_ctx, f);
        return rc;
    }
    p->lfd = f;
    *port = bound;
    return PLIS_OK;
}

plis_rc_t plis_accept(plis_t *p, uint32_t *conn) {
    if (p == NULL || conn == NULL || p->lfd < 0) {
        return PLIS_ARG;
    }
    uint32_t slot = 0u;
    while (slot < PLIS_MAX_CONN && p->fd[slot] >= 0) {
        slot++;
    }
    if (slot == PLIS_MAX_CONN) {
        return PLIS_AGAIN;
    }
    int64_t r = p->sys->accept(p->sys_ctx, p->lfd);
    if (r < 0) {
        return map_err(r);
    }
    p->fd[slot] = (int32_t)r;
    *conn = slot;
    return PLIS_OK;
}

plis_rc_t plis_recv(plis_t *p, uint32_t conn, void *buf, size_t cap, size_t *n) {
    if (p == NULL || buf == NULL || n == NULL || cap == 0u || !plis_conn_open(p, conn)) {
        return PLIS_ARG;
    }
    int64_t r = p->sys->recv(p->sys_ctx, p->fd[conn], buf, cap);
    if (r < 0) {
        return map_err(r);
    }
    *n = (size_t)r;
    return PLIS_OK;
}

plis_rc_t plis_send(plis_t *p, uint32_t conn, const void *buf, size_t len, size_t *n) {
    if (p == NULL || buf == NULL || n == NULL || len == 0u || !plis_conn_open(p, conn)) {
        return PLIS_ARG;
    }
    int64_t r = p->sys->send(p->sys_ctx, p->fd[conn], buf, len);
    if (r < 0) {
        return map_err(r);
    }
    if (r == 0) {
        return PLIS_AGAIN;
    }
    *n = (size_t)r;
    return PLIS_OK;
}

plis_rc_t plis_wait(plis_t *p, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0) {
        return PLIS_ARG;
    }
    int fds[1u + PLIS_MAX_CONN];
    size_t n = 0u;
    fds[n++] = p->lfd;
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        if (p->fd[i] >= 0) {
            fds[n++] = p->fd[i];
        }
    }
    int64_t r = p->sys->wait_readable(p->sys_ctx, fds, n, timeout_ms);
    if (r < 0) {
        return r == -(int64_t)EINTR ? PLIS_AGAIN : PLIS_NET;
    }
    return r == 0 ? PLIS_AGAIN : PLIS_OK;
}

static size_t watched_fds(const plis_t *p, uint32_t watch, int *fds) {
    size_t count = 0u;
    if ((watch & PLIS_WATCH_LISTENER) != 0u) {
        fds[count++] = p->lfd;
    }
    for (uint32_t slot = 0; slot < PLIS_MAX_CONN; slot++) {
        if ((watch & (1u << slot)) != 0u && p->fd[slot] >= 0) {
            fds[count++] = p->fd[slot];
        }
    }
    return count;
}

plis_rc_t plis_wait_some(plis_t *p, uint32_t watch, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0) {
        return PLIS_ARG;
    }
    int fds[1u + PLIS_MAX_CONN];
    size_t count = watched_fds(p, watch, fds);
    int64_t ready = p->sys->wait_readable(p->sys_ctx, fds, count, timeout_ms);
    if (ready < 0) {
        return ready == -(int64_t)EINTR ? PLIS_AGAIN : PLIS_NET;
    }
    return ready == 0 ? PLIS_AGAIN : PLIS_OK;
}

plis_rc_t plis_wait_conn(plis_t *p, uint32_t conn, plis_want_t want, uint32_t timeout_ms) {
    if (p == NULL || p->lfd < 0 || !plis_conn_open(p, conn) || (want != PLIS_READABLE && want != PLIS_WRITABLE)) {
        return PLIS_ARG;
    }
    int64_t r = p->sys->wait_fd(p->sys_ctx, p->fd[conn], want == PLIS_WRITABLE, timeout_ms);
    if (r < 0) {
        return r == -(int64_t)EINTR ? PLIS_AGAIN : PLIS_NET;
    }
    return r == 0 ? PLIS_AGAIN : PLIS_OK;
}

plis_rc_t plis_close_conn(plis_t *p, uint32_t conn) {
    if (!plis_conn_open(p, conn)) {
        return PLIS_ARG;
    }
    (void)p->sys->close(p->sys_ctx, p->fd[conn]);
    p->fd[conn] = -1;
    return PLIS_OK;
}

plis_rc_t plis_close(plis_t *p) {
    if (!plis_is_listening(p)) {
        return PLIS_ARG;
    }
    for (uint32_t i = 0; i < PLIS_MAX_CONN; i++) {
        if (p->fd[i] >= 0) {
            (void)p->sys->close(p->sys_ctx, p->fd[i]);
        }
    }
    (void)p->sys->close(p->sys_ctx, p->lfd);
    reset(p);
    return PLIS_OK;
}
