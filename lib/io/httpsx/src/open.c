#include "lib/io/httpsx/src/internal.h"

static ports_stream_err_t attempt(httpsx_obj_t *o, ports_stream_t port, core_str_t host)
{
    ports_stream_err_t e;
    o->reached = false;
    o->tried_fd = -1;
    e = port.ops->connect(port.ctx, host, HTTPSX_PORT, o->deadline_ms);
    if (e == PORTS_STREAM_OK && o->reached) {
        httpsx_memo_keep(o, host, &o->reached_addr);
    }
    return e;
}

static bool worth_a_lookup(ports_stream_err_t e)
{
    return e == PORTS_STREAM_E_NET || e == PORTS_STREAM_E_TLS;
}

static httpsx_rc_t open_failure(const httpsx_obj_t *o, ports_stream_err_t e)
{
    if (e == PORTS_STREAM_E_NET && httpsx_late(o)) {
        return HTTPSX_E_TIMEOUT;
    }
    switch (e) {
    case PORTS_STREAM_OK:
        return HTTPSX_OK;
    case PORTS_STREAM_E_TLS:
        return HTTPSX_E_TLS;
    case PORTS_STREAM_E_TIMEOUT:
        return HTTPSX_E_TIMEOUT;
    default:
        return HTTPSX_E_UNREACHABLE;
    }
}

httpsx_rc_t httpsx_open(httpsx_obj_t *o, ports_stream_t port, core_str_t host)
{
    httpsx_memo_t *m = httpsx_memo_find(o, host);
    ports_stream_err_t e;
    o->hint = m;
    e = attempt(o, port, host);
    o->hint = NULL;
    if (e != PORTS_STREAM_OK && m != NULL) {
        httpsx_memo_forget(m);
        if (worth_a_lookup(e)) {
            e = attempt(o, port, host);
        }
    }
    return open_failure(o, e);
}
