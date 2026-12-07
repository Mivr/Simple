#include <string.h>

#include "lib/io/httpsx/src/internal.h"

static httpsx_obj_t *obj_of(void *ctx)
{
    return (httpsx_obj_t *) ctx;
}

static const pnet_sys_t *under(const httpsx_obj_t *o)
{
    return o->cfg.net;
}

static int64_t memo_resolve(void *ctx, const char *host, pnet_addr_t *out, size_t cap, size_t *n)
{
    httpsx_obj_t *o = obj_of(ctx);
    if (o->hint == NULL) {
        return under(o)->resolve(o->cfg.net_ctx, host, out, cap, n);
    }
    out[0] = o->hint->addr;
    *n = 1u;
    return 0;
}

static int64_t memo_socket(void *ctx, uint8_t family)
{
    httpsx_obj_t *o = obj_of(ctx);
    return under(o)->socket(o->cfg.net_ctx, family);
}

static void note_reached(httpsx_obj_t *o)
{
    o->reached = true;
    o->reached_addr = o->tried;
}

static int64_t memo_connect(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port)
{
    httpsx_obj_t *o = obj_of(ctx);
    int64_t r;
    o->connect_began = true;
    r = under(o)->connect(o->cfg.net_ctx, fd, addr, port);
    o->tried = *addr;
    o->tried_fd = fd;
    if (r == 0) {
        note_reached(o);
    }
    return r;
}

static int64_t memo_so_error(void *ctx, int fd)
{
    httpsx_obj_t *o = obj_of(ctx);
    int64_t r = under(o)->so_error(o->cfg.net_ctx, fd);
    if (r == 0 && fd == o->tried_fd) {
        note_reached(o);
    }
    return r;
}

static int64_t memo_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms)
{
    httpsx_obj_t *o = obj_of(ctx);
    return under(o)->poll(o->cfg.net_ctx, fd, events, timeout_ms);
}

static int64_t memo_send(void *ctx, int fd, const void *buf, size_t len)
{
    httpsx_obj_t *o = obj_of(ctx);
    return under(o)->send(o->cfg.net_ctx, fd, buf, len);
}

static int64_t memo_recv(void *ctx, int fd, void *buf, size_t cap)
{
    httpsx_obj_t *o = obj_of(ctx);
    return under(o)->recv(o->cfg.net_ctx, fd, buf, cap);
}

static int64_t memo_close(void *ctx, int fd)
{
    httpsx_obj_t *o = obj_of(ctx);
    return under(o)->close(o->cfg.net_ctx, fd);
}

static uint64_t memo_now(void *ctx)
{
    httpsx_obj_t *o = obj_of(ctx);
    return o->cfg.clock.ops->now_ms(o->cfg.clock.ctx);
}

static const pnet_sys_t k_memo_net = {memo_resolve, memo_socket,  memo_connect, memo_so_error, memo_poll,
                                      memo_send,    memo_recv,    memo_close,   memo_now};

const pnet_sys_t *httpsx_memo_net(void)
{
    return &k_memo_net;
}

static bool memo_is(const httpsx_memo_t *m, core_str_t host)
{
    return m->host_len == host.len && memcmp(m->host, host.ptr, host.len) == 0;
}

httpsx_memo_t *httpsx_memo_find(httpsx_obj_t *o, core_str_t host)
{
    size_t i;
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        if (o->memo[i].host_len != 0u && memo_is(&o->memo[i], host)) {
            o->uses++;
            o->memo[i].last_use = o->uses;
            return &o->memo[i];
        }
    }
    return NULL;
}

static httpsx_memo_t *memo_slot(httpsx_obj_t *o)
{
    httpsx_memo_t *oldest = &o->memo[0];
    size_t i;
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        if (o->memo[i].host_len == 0u) {
            return &o->memo[i];
        }
        if (o->memo[i].last_use < oldest->last_use) {
            oldest = &o->memo[i];
        }
    }
    return oldest;
}

void httpsx_memo_keep(httpsx_obj_t *o, core_str_t host, const pnet_addr_t *addr)
{
    httpsx_memo_t *m = httpsx_memo_find(o, host);
    if (m == NULL) {
        m = memo_slot(o);
        memcpy(m->host, host.ptr, host.len);
        m->host_len = host.len;
        o->uses++;
        m->last_use = o->uses;
    }
    m->addr = *addr;
}

void httpsx_memo_forget(httpsx_memo_t *m)
{
    memset(m, 0, sizeof *m);
}
