/* lib/io/tls_stream/src/pnet.c: the production transport (see tls_stream.h, seam 1) as a seam table over posix_net.
 * Every blocking step is posix_net's, bounded by the deadline its stream port remembered at connect. */
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/tls_stream/tls_stream.h"

/* A positive errno for a failed stream result (never called with PORTS_STREAM_OK). */
static int errno_of(ports_stream_err_t e)
{
    switch (e) {
    case PORTS_STREAM_E_TIMEOUT:
        return ETIMEDOUT;
    case PORTS_STREAM_E_CLOSED:
        return ENOTCONN;
    case PORTS_STREAM_E_ARG:
        return EINVAL;
    default:
        return EIO;
    }
}

/* The transport state of this table is always the pnet_t given to tls_stream_pnet_transport(). */
static pnet_t *pnet_of(tls_stream_tctx_t *ctx)
{
    return (pnet_t *) ctx;
}

static int pnet_tconnect(tls_stream_tctx_t *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms)
{
    ports_stream_t sp = pnet_stream_port(pnet_of(ctx));
    ports_stream_err_t e = sp.ops->connect(sp.ctx, host, port, deadline_ms);
    return e == PORTS_STREAM_OK ? 0 : errno_of(e);
}

static long pnet_tsend(tls_stream_tctx_t *ctx, const void *buf, size_t len)
{
    ports_stream_t sp = pnet_stream_port(pnet_of(ctx));
    ports_stream_err_t e = sp.ops->write(sp.ctx, buf, len);
    return e == PORTS_STREAM_OK ? (long) len : -(long) errno_of(e);
}

static long pnet_trecv(tls_stream_tctx_t *ctx, void *buf, size_t cap)
{
    ports_stream_t sp = pnet_stream_port(pnet_of(ctx));
    size_t n;
    ports_stream_err_t e = sp.ops->read(sp.ctx, buf, cap, &n);
    if (e == PORTS_STREAM_OK) {
        return (long) n;
    }
    /* a read timeout consumed nothing: EAGAIN lets the adapter call wait(), which reports the passed deadline */
    return e == PORTS_STREAM_E_TIMEOUT ? -(long) EAGAIN : -(long) errno_of(e);
}

static int pnet_twait(tls_stream_tctx_t *ctx, bool for_write, uint64_t deadline_ms)
{
    switch (pnet_wait(pnet_of(ctx), for_write ? PNET_POLL_OUT : PNET_POLL_IN, deadline_ms)) {
    case PNET_OK:
        return 0;
    case PNET_E_TIMEOUT:
        return ETIMEDOUT;
    case PNET_E_CLOSED:
        return ENOTCONN;
    case PNET_E_ARG:
        return EINVAL;
    default:
        return EIO;
    }
}

static void pnet_tclose(tls_stream_tctx_t *ctx)
{
    ports_stream_t sp = pnet_stream_port(pnet_of(ctx));
    (void) sp.ops->close(sp.ctx);
}

static const tls_stream_transport_ops_t k_ops = {pnet_tconnect, pnet_tsend, pnet_trecv, pnet_twait, pnet_tclose};

tls_stream_transport_t tls_stream_pnet_transport(pnet_t *p)
{
    tls_stream_transport_t t;
    t.ops = &k_ops;
    t.ctx = p;
    return t;
}
