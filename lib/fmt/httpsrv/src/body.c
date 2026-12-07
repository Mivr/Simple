#include <limits.h>
#include <string.h>

#include "lib/fmt/httpsrv/src/internal.h"

enum { HEX_DIGIT_BITS = 4, SIZE_BITS = sizeof(uint64_t) * CHAR_BIT, TOP_DIGIT_SHIFT = SIZE_BITS - HEX_DIGIT_BITS };

typedef struct chunk_walk_t {
    size_t pos;
    size_t framing;
    size_t decoded;
} chunk_walk_t;

httpsrv_rc_t hs_check_framing(const hs_parse_t *p) {
    const httpsrv_req_t *req = p->req;
    if (req->minor == 1 && p->n_host == 0) {
        return HTTPSRV_BAD_REQUEST;
    }
    if (p->has_coding && (p->has_length || req->minor == 0)) {
        return HTTPSRV_BAD_REQUEST;
    }
    if (p->has_other_coding) {
        return HTTPSRV_NOT_IMPLEMENTED;
    }
    if (p->has_coding && p->n_chunked != 1) {
        return HTTPSRV_BAD_REQUEST;
    }
    if (!p->has_coding && !p->has_length && req->method == HTTPSRV_POST) {
        return HTTPSRV_LENGTH_REQUIRED;
    }
    if (p->has_length && p->content_length > (uint64_t)p->max_body) {
        return HTTPSRV_BODY_TOO_LARGE;
    }
    return HTTPSRV_DONE;
}

static httpsrv_rc_t framing_line(const hs_parse_t *p, chunk_walk_t *w, hs_line_t *line) {
    size_t room = (size_t)HTTPSRV_MAX_HEAD - w->framing;
    size_t avail = p->len - w->pos;
    size_t limit = w->pos + (avail < room ? avail : room);
    httpsrv_rc_t rc = hs_find_line(p->buf, w->pos, limit, line);
    if (rc == HTTPSRV_NEED_MORE && avail >= room) {
        return HTTPSRV_BODY_TOO_LARGE;
    }
    if (rc == HTTPSRV_DONE) {
        w->framing += line->next - w->pos;
        w->pos = line->next;
    }
    return rc;
}

static bool chunk_ext_ok(const char *buf, size_t at, size_t end) {
    if (at == end) {
        return true;
    }
    at = hs_span(buf, at, end, hs_is_ows);
    if (at == end || buf[at] != ';') {
        return false;
    }
    return hs_span(buf, at + 1, end, hs_is_text) == end;
}

static size_t hex_run(const char *buf, size_t at, size_t end, uint64_t *value) {
    uint64_t n = 0;
    while (at < end && hs_hex_value(buf[at]) >= 0) {
        if ((n >> TOP_DIGIT_SHIFT) != 0) {
            return SIZE_MAX;
        }
        n = (n << HEX_DIGIT_BITS) | (uint64_t)hs_hex_value(buf[at]);
        at++;
    }
    *value = n;
    return at;
}

static httpsrv_rc_t chunk_size(const char *buf, hs_line_t line, uint64_t *size) {
    size_t at = hex_run(buf, line.start, line.end, size);
    if (at == SIZE_MAX || at == line.start || !chunk_ext_ok(buf, at, line.end)) {
        return HTTPSRV_BAD_REQUEST;
    }
    return HTTPSRV_DONE;
}

static httpsrv_rc_t chunk_data(const hs_parse_t *p, chunk_walk_t *w, size_t size) {
    size_t avail = p->len - w->pos;
    if ((size_t)HTTPSRV_MAX_HEAD - w->framing < HTTP_CRLF_LENGTH) {
        return HTTPSRV_BODY_TOO_LARGE;
    }
    if (avail < HTTP_CRLF_LENGTH || avail - HTTP_CRLF_LENGTH < size) {
        return HTTPSRV_NEED_MORE;
    }
    const char *after = p->buf + w->pos + size;
    if (after[0] != '\r' || after[1] != '\n') {
        return HTTPSRV_BAD_REQUEST;
    }
    w->pos += size + HTTP_CRLF_LENGTH;
    w->framing += HTTP_CRLF_LENGTH;
    w->decoded += size;
    return HTTPSRV_DONE;
}

static httpsrv_rc_t scan_chunk(const hs_parse_t *p, chunk_walk_t *w, bool *last) {
    hs_line_t line;
    uint64_t size = 0;
    httpsrv_rc_t rc = framing_line(p, w, &line);
    if (rc == HTTPSRV_DONE) {
        rc = chunk_size(p->buf, line, &size);
    }
    if (rc != HTTPSRV_DONE || size == 0) {
        *last = true;
        return rc;
    }
    if (size > (uint64_t)(p->max_body - w->decoded)) {
        return HTTPSRV_BODY_TOO_LARGE;
    }
    return chunk_data(p, w, (size_t)size);
}

static httpsrv_rc_t scan_trailers(const hs_parse_t *p, chunk_walk_t *w) {
    hs_line_t line;
    core_str_t name;
    core_str_t value;
    httpsrv_rc_t rc = framing_line(p, w, &line);
    while (rc == HTTPSRV_DONE && line.start != line.end) {
        if (!hs_field_syntax(p->buf, line, &name, &value)) {
            return HTTPSRV_BAD_REQUEST;
        }
        rc = framing_line(p, w, &line);
    }
    return rc;
}

static void move_down(char *dst, const char *src, size_t n) {
    for (size_t i = 0; i < n; i++) {
        dst[i] = src[i];
    }
}

static size_t decode_chunks(char *buf, size_t start, size_t end) {
    size_t src = start;
    size_t dst = start;
    for (;;) {
        uint64_t size = 0;
        const char *lf = memchr(buf + src, '\n', end - src);
        if (hex_run(buf, src, end, &size) == SIZE_MAX || lf == NULL || size == 0) {
            return dst - start;
        }
        src = (size_t)(lf - buf) + 1;
        move_down(buf + dst, buf + src, (size_t)size);
        dst += (size_t)size;
        src += (size_t)size + HTTP_CRLF_LENGTH;
    }
}

static httpsrv_rc_t chunked_body(hs_parse_t *p, size_t *consumed) {
    chunk_walk_t w = {p->head_end, 0, 0};
    bool last = false;
    httpsrv_rc_t rc = HTTPSRV_DONE;
    while (rc == HTTPSRV_DONE && !last) {
        rc = scan_chunk(p, &w, &last);
    }
    if (rc == HTTPSRV_DONE) {
        rc = scan_trailers(p, &w);
    }
    if (rc != HTTPSRV_DONE) {
        return rc;
    }
    p->req->body = hs_view(p->buf, p->head_end, p->head_end + decode_chunks(p->buf, p->head_end, w.pos));
    *consumed = w.pos;
    return HTTPSRV_DONE;
}

static httpsrv_rc_t sized_body(hs_parse_t *p, size_t *consumed) {
    size_t have = p->len - p->head_end;
    if ((uint64_t)have < p->content_length) {
        return HTTPSRV_NEED_MORE;
    }
    size_t n = (size_t)p->content_length;
    p->req->body = hs_view(p->buf, p->head_end, p->head_end + n);
    *consumed = p->head_end + n;
    return HTTPSRV_DONE;
}

httpsrv_rc_t hs_parse_body(hs_parse_t *p, size_t *consumed) {
    if (p->has_coding) {
        return chunked_body(p, consumed);
    }
    if (p->has_length) {
        return sized_body(p, consumed);
    }
    p->req->body = hs_view(p->buf, p->head_end, p->head_end);
    *consumed = p->head_end;
    return HTTPSRV_DONE;
}
