#ifndef HTTPSRV_H
#define HTTPSRV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { HTTPSRV_MAX_HEAD = 8192 };
enum { HTTPSRV_MAX_HEADERS = 48 };

typedef enum httpsrv_method_t {
    HTTPSRV_GET = 1,
    HTTPSRV_POST,
    HTTPSRV_DELETE,
    HTTPSRV_OPTIONS,
    HTTPSRV_HEAD,
    HTTPSRV_OTHER
} httpsrv_method_t;

typedef enum httpsrv_rc_t {
    HTTPSRV_NEED_MORE = 0,
    HTTPSRV_DONE,
    HTTPSRV_BAD_REQUEST,
    HTTPSRV_LENGTH_REQUIRED,
    HTTPSRV_BODY_TOO_LARGE,
    HTTPSRV_HEAD_TOO_LARGE,
    HTTPSRV_NOT_IMPLEMENTED,
    HTTPSRV_VERSION
} httpsrv_rc_t;

typedef struct httpsrv_hdr_t {
    core_str_t name, value;
} httpsrv_hdr_t;

typedef struct httpsrv_req_t {
    httpsrv_method_t method;
    core_str_t target;
    core_str_t path;
    uint8_t minor;
    bool keep_alive;
    httpsrv_hdr_t hdr[HTTPSRV_MAX_HEADERS];
    uint8_t n_hdr;
    core_str_t body;
} httpsrv_req_t;

_Static_assert(HTTPSRV_MAX_HEADERS <= UINT8_MAX, "n_hdr counts the header slots in a uint8_t");

httpsrv_rc_t httpsrv_parse(char *buf, size_t len, size_t max_body, httpsrv_req_t *req, size_t *consumed);

core_str_t httpsrv_header(const httpsrv_req_t *req, core_str_t name);

uint16_t httpsrv_status_of(httpsrv_rc_t rc);

bool httpsrv_write_response(core_buf_t *out, uint16_t status, const httpsrv_hdr_t *hdrs, size_t n_hdrs,
                            core_str_t body, bool keep_alive);
#endif
