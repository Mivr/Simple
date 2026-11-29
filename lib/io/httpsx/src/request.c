#include <string.h>

#include "lib/fmt/url/url.h"
#include "lib/io/httpsx/src/internal.h"

enum { METHOD_MAX = 16 };

static bool slice_ok(core_str_t s)
{
    return s.ptr != NULL || s.len == 0u;
}

static bool upper_letters(core_str_t s)
{
    size_t i;
    for (i = 0; i < s.len; i++) {
        if (s.ptr[i] < 'A' || s.ptr[i] > 'Z') {
            return false;
        }
    }
    return true;
}

static bool method_ok(core_str_t m)
{
    static const core_str_t head = {"HEAD", 4u};
    return m.len >= 1u && m.len <= METHOD_MAX && upper_letters(m) && !core_str_eq(m, head);
}

static bool path_ok(core_str_t p)
{
    size_t i;
    if (p.len == 0u || p.ptr[0] != '/') {
        return false;
    }
    for (i = 0; i < p.len; i++) {
        if (p.ptr[i] < 0x21 || p.ptr[i] > 0x7e) {
            return false;
        }
    }
    return true;
}

bool httpsx_field_ok(core_str_t value)
{
    size_t i;
    if (value.len == 0u) {
        return true;
    }
    if (value.ptr[0] == ' ' || value.ptr[value.len - 1u] == ' ') {
        return false;
    }
    for (i = 0; i < value.len; i++) {
        if (value.ptr[i] < 0x20 || value.ptr[i] > 0x7e) {
            return false;
        }
    }
    return true;
}

static bool slices_ok(const httpsx_request_t *rq)
{
    return slice_ok(rq->method) && slice_ok(rq->host) && slice_ok(rq->path) && slice_ok(rq->content_type) &&
           slice_ok(rq->authorization) && slice_ok(rq->body);
}

bool httpsx_request_ok(const httpsx_request_t *rq)
{
    return slices_ok(rq) && method_ok(rq->method) && rq->host.len <= HTTPSX_HOST_MAX && http_host_valid(rq->host) &&
           path_ok(rq->path) && httpsx_field_ok(rq->content_type) && httpsx_field_ok(rq->authorization);
}

static void put_cstr(core_buf_t *out, const char *s)
{
    core_buf_put(out, s, strlen(s));
}

static void put_field(core_buf_t *out, const char *name, core_str_t value)
{
    put_cstr(out, name);
    core_buf_put_str(out, value);
    put_cstr(out, "\r\n");
}

static void put_optional_fields(core_buf_t *out, const httpsx_request_t *rq)
{
    if (rq->content_type.len != 0u) {
        put_field(out, "Content-Type: ", rq->content_type);
    }
    if (rq->authorization.len != 0u) {
        put_field(out, "Authorization: ", rq->authorization);
    }
    if (rq->body.len != 0u) {
        put_cstr(out, "Content-Length: ");
        core_buf_put_u64(out, rq->body.len);
        put_cstr(out, "\r\n");
    }
}

bool httpsx_head_write(core_buf_t *out, const httpsx_request_t *rq, core_str_t user_agent)
{
    core_buf_put_str(out, rq->method);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, rq->path);
    put_cstr(out, " HTTP/1.1\r\n");
    put_field(out, "Host: ", rq->host);
    put_optional_fields(out, rq);
    put_cstr(out, "Accept: application/json\r\n");
    put_field(out, "User-Agent: ", user_agent);
    put_cstr(out, "Connection: close\r\n\r\n");
    return !core_buf_overflow(out);
}
