#include <string.h>

#include "lib/fmt/httpresp/httpresp.h"
#include "lib/io/httpsx/src/internal.h"

typedef enum step_t { STEP_MORE = 0, STEP_DONE, STEP_FAILED } step_t;

typedef struct verdict_t {
    step_t step;
    httpsx_rc_t rc;
} verdict_t;

static verdict_t more(void)
{
    verdict_t v = {STEP_MORE, HTTPSX_OK};
    return v;
}

static verdict_t done(void)
{
    verdict_t v = {STEP_DONE, HTTPSX_OK};
    return v;
}

static verdict_t failed(httpsx_rc_t rc)
{
    verdict_t v = {STEP_FAILED, rc};
    return v;
}

static verdict_t take_body(httpsx_obj_t *o, core_str_t data)
{
    if (data.len > o->cap - o->body_len) {
        return failed(HTTPSX_E_TOO_LARGE);
    }
    memcpy(o->body + o->body_len, data.ptr, data.len);
    o->body_len += data.len;
    return more();
}

static verdict_t on_event(httpsx_obj_t *o, const http_event_t *ev)
{
    switch (ev->kind) {
    case HTTP_EV_STATUS:
        o->status = (uint16_t) ev->status;
        return more();
    case HTTP_EV_HEADER:
        httpsx_retry_after_take(o, ev->name, ev->value);
        return more();
    case HTTP_EV_HEADERS_END:
        return ev->framing == HTTP_FRAMING_LENGTH && ev->content_length > o->cap ? failed(HTTPSX_E_TOO_LARGE)
                                                                                : more();
    case HTTP_EV_BODY:
        return take_body(o, ev->data);
    case HTTP_EV_END:
        return done();
    default:
        return more();
    }
}

static verdict_t feed(httpsx_obj_t *o, size_t n)
{
    core_str_t input = {o->cfg.in, n};
    http_event_t ev;
    verdict_t v = more();
    do {
        if (http_parser_next(&o->parser, &input, &ev) != HTTP_OK) {
            return failed(HTTPSX_E_BAD_ANSWER);
        }
        v = on_event(o, &ev);
    } while (v.step == STEP_MORE && ev.kind != HTTP_EV_NONE);
    return v;
}

static verdict_t at_end(httpsx_obj_t *o)
{
    http_event_t ev;
    http_status_t st = http_parser_eof(&o->parser, &ev);
    return st == HTTP_OK && ev.kind == HTTP_EV_END ? done() : failed(HTTPSX_E_BAD_ANSWER);
}

static httpsx_rc_t read_failure(ports_stream_err_t e)
{
    switch (e) {
    case PORTS_STREAM_E_TIMEOUT:
        return HTTPSX_E_TIMEOUT;
    case PORTS_STREAM_E_TLS:
        return HTTPSX_E_TLS;
    default:
        return HTTPSX_E_BAD_ANSWER;
    }
}

static verdict_t read_some(httpsx_obj_t *o, ports_stream_t port)
{
    size_t n = 0;
    ports_stream_err_t e = port.ops->read(port.ctx, o->cfg.in, o->cfg.in_cap, &n);
    if (e != PORTS_STREAM_OK) {
        return failed(read_failure(e));
    }
    return n == 0u ? at_end(o) : feed(o, n);
}

httpsx_rc_t httpsx_answer_read(httpsx_obj_t *o, ports_stream_t port)
{
    verdict_t v = more();
    (void) http_parser_init(&o->parser);
    o->status = 0;
    o->body_len = 0;
    o->retry_after_lines = 0;
    o->retry_after_s = 0;
    while (v.step == STEP_MORE) {
        v = read_some(o, port);
    }
    return v.rc;
}
