#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/httpsrv/src/internal.h"

static const struct {
    uint16_t status;
    const char *reason;
} reasons[] = {
    {200, "OK"},
    {201, "Created"},
    {202, "Accepted"},
    {203, "Non-Authoritative Information"},
    {205, "Reset Content"},
    {206, "Partial Content"},
    {300, "Multiple Choices"},
    {301, "Moved Permanently"},
    {302, "Found"},
    {303, "See Other"},
    {307, "Temporary Redirect"},
    {308, "Permanent Redirect"},
    {400, "Bad Request"},
    {401, "Unauthorized"},
    {403, "Forbidden"},
    {404, "Not Found"},
    {405, "Method Not Allowed"},
    {406, "Not Acceptable"},
    {408, "Request Timeout"},
    {409, "Conflict"},
    {410, "Gone"},
    {411, "Length Required"},
    {412, "Precondition Failed"},
    {413, "Content Too Large"},
    {414, "URI Too Long"},
    {415, "Unsupported Media Type"},
    {416, "Range Not Satisfiable"},
    {417, "Expectation Failed"},
    {421, "Misdirected Request"},
    {422, "Unprocessable Content"},
    {426, "Upgrade Required"},
    {428, "Precondition Required"},
    {429, "Too Many Requests"},
    {431, "Request Header Fields Too Large"},
    {500, "Internal Server Error"},
    {501, "Not Implemented"},
    {502, "Bad Gateway"},
    {503, "Service Unavailable"},
    {504, "Gateway Timeout"},
    {505, "HTTP Version Not Supported"},
};

static core_str_t reason_of(uint16_t status) {
    for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; i++) {
        if (reasons[i].status == status) {
            return core_str_from_cstr(reasons[i].reason);
        }
    }
    return (core_str_t){NULL, 0};
}

static bool status_allowed(uint16_t status) {
    return status >= 200 && status <= 599 && status != 204 && status != 304;
}

static bool str_valid(core_str_t s) {
    return s.ptr != NULL || s.len == 0;
}

static bool reserved_name(core_str_t name) {
    return hs_is_named(name, "content-length") || hs_is_named(name, "connection") ||
           hs_is_named(name, "transfer-encoding");
}

static bool header_allowed(httpsrv_hdr_t h) {
    if (!str_valid(h.name) || !str_valid(h.value) || h.name.len == 0 || reserved_name(h.name)) {
        return false;
    }
    if (hs_span(h.name.ptr, 0, h.name.len, hs_is_tchar) != h.name.len) {
        return false;
    }
    if (h.value.len == 0) {
        return true;
    }
    return hs_span(h.value.ptr, 0, h.value.len, hs_is_text) == h.value.len &&
           !hs_is_ows((unsigned char)h.value.ptr[0]) && !hs_is_ows((unsigned char)h.value.ptr[h.value.len - 1]);
}

static bool response_allowed(uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs, core_str_t body) {
    if (!status_allowed(status) || !str_valid(body) || (hdrs == NULL && n_hdrs > 0)) {
        return false;
    }
    for (size_t i = 0; i < n_hdrs; i++) {
        if (!header_allowed(hdrs[i])) {
            return false;
        }
    }
    return true;
}

static void put_field(core_buf_t *out, core_str_t name, core_str_t value) {
    core_buf_put_str(out, name);
    core_buf_put(out, ": ", 2);
    core_buf_put_str(out, value);
    core_buf_put(out, "\r\n", 2);
}

static void put_head(core_buf_t *out, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs) {
    core_buf_put_str(out, core_str_from_cstr("HTTP/1.1 "));
    core_buf_put_u64(out, status);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, reason_of(status));
    core_buf_put(out, "\r\n", 2);
    for (size_t i = 0; i < n_hdrs; i++) {
        put_field(out, hdrs[i].name, hdrs[i].value);
    }
}

bool httpsrv_write_response(core_buf_t *out, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs,
                            core_str_t body, bool keep_alive) {
    if (out == NULL || !response_allowed(status, hdrs, n_hdrs, body)) {
        return false;
    }
    size_t start = core_buf_len(out);
    put_head(out, status, hdrs, n_hdrs);
    core_buf_put_str(out, core_str_from_cstr("Content-Length: "));
    core_buf_put_u64(out, body.len);
    core_buf_put(out, "\r\n", 2);
    put_field(out, core_str_from_cstr("Connection"), core_str_from_cstr(keep_alive ? "keep-alive" : "close"));
    core_buf_put(out, "\r\n", 2);
    core_buf_put_str(out, body);
    if (core_buf_overflow(out)) {
        core_buf_truncate(out, start);
        return false;
    }
    return true;
}
