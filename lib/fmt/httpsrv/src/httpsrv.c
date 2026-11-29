#include <string.h>

#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/httpsrv/src/internal.h"

static bool keep_alive_of(const hs_parse_t *p) {
    if (p->asks_close) {
        return false;
    }
    return p->req->minor == 1 || p->asks_keep_alive;
}

static httpsrv_rc_t parse_request(hs_parse_t *p, size_t *consumed) {
    httpsrv_rc_t rc = hs_parse_head(p);
    if (rc == HTTPSRV_DONE) {
        rc = hs_check_framing(p);
    }
    if (rc != HTTPSRV_DONE) {
        return rc;
    }
    p->req->keep_alive = keep_alive_of(p);
    return hs_parse_body(p, consumed);
}

httpsrv_rc_t httpsrv_parse(char *buf, size_t len, size_t max_body, httpsrv_req_t *req, size_t *consumed) {
    if (consumed != NULL) {
        *consumed = 0;
    }
    if (req == NULL || consumed == NULL || (buf == NULL && len > 0)) {
        return HTTPSRV_BAD_REQUEST;
    }
    memset(req, 0, sizeof *req);
    if (len == 0) {
        return HTTPSRV_NEED_MORE;
    }
    hs_parse_t p = {.buf = buf, .len = len, .max_body = max_body, .req = req};
    size_t end = 0;
    httpsrv_rc_t rc = parse_request(&p, &end);
    if (rc == HTTPSRV_DONE) {
        *consumed = end;
    }
    return rc;
}

core_str_t httpsrv_header(const httpsrv_req_t *req, core_str_t name) {
    if (req == NULL || name.ptr == NULL || name.len == 0) {
        return (core_str_t){NULL, 0};
    }
    size_t n = req->n_hdr < HTTPSRV_MAX_HEADERS ? req->n_hdr : HTTPSRV_MAX_HEADERS;
    for (size_t i = 0; i < n; i++) {
        if (hs_eq_nocase(req->hdr[i].name, name)) {
            return req->hdr[i].value;
        }
    }
    return (core_str_t){NULL, 0};
}

uint16_t httpsrv_status_of(httpsrv_rc_t rc) {
    switch (rc) {
    case HTTPSRV_BAD_REQUEST:
        return 400;
    case HTTPSRV_LENGTH_REQUIRED:
        return 411;
    case HTTPSRV_BODY_TOO_LARGE:
        return 413;
    case HTTPSRV_HEAD_TOO_LARGE:
        return 431;
    case HTTPSRV_NOT_IMPLEMENTED:
        return 501;
    case HTTPSRV_VERSION:
        return 505;
    case HTTPSRV_NEED_MORE:
    case HTTPSRV_DONE:
        return 0;
    }
    return 0;
}
