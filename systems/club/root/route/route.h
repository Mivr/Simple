#ifndef ROUTE_H
#define ROUTE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/mcp/mcp.h"

enum { ROUTE_MAX_HEADERS = 1 };

typedef struct {
    const core_str_t *allowed;
    size_t n_allowed;
} route_origins_t;

typedef struct {
    core_arena_t *scratch;
    char *text;
    size_t text_cap;
    char *body;
    size_t body_cap;
} route_work_t;

typedef struct {
    uint16_t status;
    httpsrv_hdr_t hdr[ROUTE_MAX_HEADERS];
    uint8_t n_hdr;
    core_str_t body;
} route_reply_t;

route_reply_t route_request(const httpsrv_req_t *req, const route_origins_t *origins, const mcp_server_t *srv,
                            const route_work_t *work);

route_reply_t route_parse_error(httpsrv_rc_t rc);

route_reply_t route_bare(uint16_t status);

bool route_write(const route_reply_t *reply, core_buf_t *out);
#endif
