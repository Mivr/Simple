#include <string.h>

#include "lib/fmt/httpsrv/src/internal.h"

enum {
    PROTOCOL_PREFIX_LENGTH = sizeof "HTTP/" - 1,
    MAJOR_VERSION_AT = PROTOCOL_PREFIX_LENGTH,
    VERSION_DOT_AT = MAJOR_VERSION_AT + 1,
    MINOR_VERSION_AT = VERSION_DOT_AT + 1,
    VERSION_LENGTH = MINOR_VERSION_AT + 1,
    DECIMAL_BASE = 10
};

static const struct {
    const char *name;
    httpsrv_method_t method;
} methods[] = {
    {"GET", HTTPSRV_GET},         {"POST", HTTPSRV_POST}, {"DELETE", HTTPSRV_DELETE},
    {"OPTIONS", HTTPSRV_OPTIONS}, {"HEAD", HTTPSRV_HEAD},
};

static httpsrv_method_t method_of(core_str_t token) {
    for (size_t i = 0; i < sizeof methods / sizeof methods[0]; i++) {
        if (core_str_eq(token, core_str_from_cstr(methods[i].name))) {
            return methods[i].method;
        }
    }
    return HTTPSRV_OTHER;
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

static httpsrv_rc_t version_of(core_str_t v, uint8_t *minor) {
    if (v.len != VERSION_LENGTH || memcmp(v.ptr, "HTTP/", PROTOCOL_PREFIX_LENGTH) != 0 ||
        !is_digit(v.ptr[MAJOR_VERSION_AT]) || v.ptr[VERSION_DOT_AT] != '.' || !is_digit(v.ptr[MINOR_VERSION_AT])) {
        return HTTPSRV_BAD_REQUEST;
    }
    if (v.ptr[MAJOR_VERSION_AT] != '1' || (v.ptr[MINOR_VERSION_AT] != '0' && v.ptr[MINOR_VERSION_AT] != '1')) {
        return HTTPSRV_VERSION;
    }
    *minor = (uint8_t)(v.ptr[MINOR_VERSION_AT] - '0');
    return HTTPSRV_DONE;
}

static size_t word_end(const char *buf, size_t at, hs_line_t line, hs_class_fn *in_class) {
    size_t end = hs_span(buf, at, line.end, in_class);
    if (end == at || end == line.end || buf[end] != ' ') {
        return 0;
    }
    return end;
}

static httpsrv_rc_t request_line(hs_parse_t *p, hs_line_t line) {
    size_t method_end = word_end(p->buf, line.start, line, hs_is_tchar);
    if (method_end == 0) {
        return HTTPSRV_BAD_REQUEST;
    }
    size_t target_end = word_end(p->buf, method_end + 1, line, hs_is_target_char);
    if (target_end == 0) {
        return HTTPSRV_BAD_REQUEST;
    }
    httpsrv_req_t *req = p->req;
    req->method = method_of(hs_view(p->buf, line.start, method_end));
    req->target = hs_view(p->buf, method_end + 1, target_end);
    const char *query = memchr(req->target.ptr, '?', req->target.len);
    req->path = query != NULL ? hs_view(p->buf, method_end + 1, (size_t)(query - p->buf)) : req->target;
    return version_of(hs_view(p->buf, target_end + 1, line.end), &req->minor);
}

static httpsrv_rc_t content_length(hs_parse_t *p, core_str_t v) {
    uint64_t n = 0;
    if (v.len == 0) {
        return HTTPSRV_BAD_REQUEST;
    }
    for (size_t i = 0; i < v.len; i++) {
        if (!is_digit(v.ptr[i])) {
            return HTTPSRV_BAD_REQUEST;
        }
        uint64_t digit = (uint64_t)(v.ptr[i] - '0');
        if (n > (UINT64_MAX - digit) / DECIMAL_BASE) {
            return HTTPSRV_BAD_REQUEST;
        }
        n = n * DECIMAL_BASE + digit;
    }
    if (p->has_length && n != p->content_length) {
        return HTTPSRV_BAD_REQUEST;
    }
    p->has_length = true;
    p->content_length = n;
    return HTTPSRV_DONE;
}

static void transfer_codings(hs_parse_t *p, core_str_t v) {
    size_t at = 0;
    core_str_t coding;
    p->has_coding = true;
    while (hs_next_element(v, &at, &coding)) {
        if (!hs_is_named(coding, "chunked")) {
            p->has_other_coding = true;
        } else if (p->n_chunked <= 1) {
            p->n_chunked++;
        }
    }
}

static httpsrv_rc_t host(hs_parse_t *p, core_str_t v) {
    if (p->n_host > 0 || hs_span(v.ptr, 0, v.len, hs_is_host_char) != v.len) {
        return HTTPSRV_BAD_REQUEST;
    }
    p->n_host = 1;
    return HTTPSRV_DONE;
}

static void connection_options(hs_parse_t *p, core_str_t v) {
    size_t at = 0;
    core_str_t option;
    while (hs_next_element(v, &at, &option)) {
        p->asks_close = p->asks_close || hs_is_named(option, "close");
        p->asks_keep_alive = p->asks_keep_alive || hs_is_named(option, "keep-alive");
    }
}

static httpsrv_rc_t field_meaning(hs_parse_t *p, core_str_t name, core_str_t value) {
    if (hs_is_named(name, "content-length")) {
        return content_length(p, value);
    }
    if (hs_is_named(name, "host")) {
        return host(p, value);
    }
    if (hs_is_named(name, "transfer-encoding")) {
        transfer_codings(p, value);
    } else if (hs_is_named(name, "connection")) {
        connection_options(p, value);
    }
    return HTTPSRV_DONE;
}

static httpsrv_rc_t field_line(hs_parse_t *p, hs_line_t line) {
    core_str_t name;
    core_str_t value;
    if (!hs_field_syntax(p->buf, line, &name, &value)) {
        return HTTPSRV_BAD_REQUEST;
    }
    if (p->req->n_hdr >= HTTPSRV_MAX_HEADERS) {
        return HTTPSRV_HEAD_TOO_LARGE;
    }
    p->req->hdr[p->req->n_hdr] = (httpsrv_hdr_t){name, value};
    p->req->n_hdr++;
    return field_meaning(p, name, value);
}

static httpsrv_rc_t next_head_line(const hs_parse_t *p, hs_line_t *line) {
    size_t limit = p->len < (size_t)HTTPSRV_MAX_HEAD ? p->len : (size_t)HTTPSRV_MAX_HEAD;
    httpsrv_rc_t rc = hs_find_line(p->buf, p->pos, limit, line);
    if (rc == HTTPSRV_NEED_MORE && p->len >= (size_t)HTTPSRV_MAX_HEAD) {
        return HTTPSRV_HEAD_TOO_LARGE;
    }
    return rc;
}

httpsrv_rc_t hs_parse_head(hs_parse_t *p) {
    hs_line_t line;
    httpsrv_rc_t rc = next_head_line(p, &line);
    if (rc == HTTPSRV_DONE) {
        rc = request_line(p, line);
    }
    while (rc == HTTPSRV_DONE) {
        p->pos = line.next;
        rc = next_head_line(p, &line);
        if (rc == HTTPSRV_DONE && line.start == line.end) {
            p->head_end = line.next;
            return HTTPSRV_DONE;
        }
        if (rc == HTTPSRV_DONE) {
            rc = field_line(p, line);
        }
    }
    return rc;
}
