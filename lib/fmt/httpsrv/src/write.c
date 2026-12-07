#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/httpsrv/src/internal.h"

enum { FIELD_SEPARATOR_LENGTH = sizeof ": " - 1 };

static const struct {
    uint16_t status;
    const char *reason;
} reasons[] = {
    {HTTP_STATUS_OK, "OK"},
    {HTTP_STATUS_CREATED, "Created"},
    {HTTP_STATUS_ACCEPTED, "Accepted"},
    {HTTP_STATUS_NON_AUTHORITATIVE_INFORMATION, "Non-Authoritative Information"},
    {HTTP_STATUS_RESET_CONTENT, "Reset Content"},
    {HTTP_STATUS_PARTIAL_CONTENT, "Partial Content"},
    {HTTP_STATUS_MULTIPLE_CHOICES, "Multiple Choices"},
    {HTTP_STATUS_MOVED_PERMANENTLY, "Moved Permanently"},
    {HTTP_STATUS_FOUND, "Found"},
    {HTTP_STATUS_SEE_OTHER, "See Other"},
    {HTTP_STATUS_TEMPORARY_REDIRECT, "Temporary Redirect"},
    {HTTP_STATUS_PERMANENT_REDIRECT, "Permanent Redirect"},
    {HTTP_STATUS_BAD_REQUEST, "Bad Request"},
    {HTTP_STATUS_UNAUTHORIZED, "Unauthorized"},
    {HTTP_STATUS_FORBIDDEN, "Forbidden"},
    {HTTP_STATUS_NOT_FOUND, "Not Found"},
    {HTTP_STATUS_METHOD_NOT_ALLOWED, "Method Not Allowed"},
    {HTTP_STATUS_NOT_ACCEPTABLE, "Not Acceptable"},
    {HTTP_STATUS_REQUEST_TIMEOUT, "Request Timeout"},
    {HTTP_STATUS_CONFLICT, "Conflict"},
    {HTTP_STATUS_GONE, "Gone"},
    {HTTP_STATUS_LENGTH_REQUIRED, "Length Required"},
    {HTTP_STATUS_PRECONDITION_FAILED, "Precondition Failed"},
    {HTTP_STATUS_CONTENT_TOO_LARGE, "Content Too Large"},
    {HTTP_STATUS_URI_TOO_LONG, "URI Too Long"},
    {HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE, "Unsupported Media Type"},
    {HTTP_STATUS_RANGE_NOT_SATISFIABLE, "Range Not Satisfiable"},
    {HTTP_STATUS_EXPECTATION_FAILED, "Expectation Failed"},
    {HTTP_STATUS_MISDIRECTED_REQUEST, "Misdirected Request"},
    {HTTP_STATUS_UNPROCESSABLE_CONTENT, "Unprocessable Content"},
    {HTTP_STATUS_UPGRADE_REQUIRED, "Upgrade Required"},
    {HTTP_STATUS_PRECONDITION_REQUIRED, "Precondition Required"},
    {HTTP_STATUS_TOO_MANY_REQUESTS, "Too Many Requests"},
    {HTTP_STATUS_REQUEST_HEADER_FIELDS_TOO_LARGE, "Request Header Fields Too Large"},
    {HTTP_STATUS_INTERNAL_SERVER_ERROR, "Internal Server Error"},
    {HTTP_STATUS_NOT_IMPLEMENTED, "Not Implemented"},
    {HTTP_STATUS_BAD_GATEWAY, "Bad Gateway"},
    {HTTP_STATUS_SERVICE_UNAVAILABLE, "Service Unavailable"},
    {HTTP_STATUS_GATEWAY_TIMEOUT, "Gateway Timeout"},
    {HTTP_STATUS_HTTP_VERSION_NOT_SUPPORTED, "HTTP Version Not Supported"},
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
    return status >= HTTP_STATUS_FINAL_FIRST && status <= HTTP_STATUS_LAST && status != HTTP_STATUS_NO_CONTENT &&
           status != HTTP_STATUS_NOT_MODIFIED;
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
    core_buf_put(out, ": ", FIELD_SEPARATOR_LENGTH);
    core_buf_put_str(out, value);
    core_buf_put(out, "\r\n", HTTP_CRLF_LENGTH);
}

static void put_head(core_buf_t *out, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs) {
    core_buf_put_str(out, core_str_from_cstr("HTTP/1.1 "));
    core_buf_put_u64(out, status);
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, reason_of(status));
    core_buf_put(out, "\r\n", HTTP_CRLF_LENGTH);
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
    core_buf_put(out, "\r\n", HTTP_CRLF_LENGTH);
    put_field(out, core_str_from_cstr("Connection"), core_str_from_cstr(keep_alive ? "keep-alive" : "close"));
    core_buf_put(out, "\r\n", HTTP_CRLF_LENGTH);
    core_buf_put_str(out, body);
    if (core_buf_overflow(out)) {
        core_buf_truncate(out, start);
        return false;
    }
    return true;
}
