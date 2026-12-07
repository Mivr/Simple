#ifndef LIB_MOD_HTTP_SRC_HTTP_INTERNAL_H
#define LIB_MOD_HTTP_SRC_HTTP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    HTTP_ROUTE_NO_ANSWER = 0,
    HTTP_ROUTE_SERVED_ELSEWHERE = 1,
    HTTP_ROUTE_FORBIDDEN = 403,
    HTTP_ROUTE_NOT_FOUND = 404,
    HTTP_ROUTE_NOT_ALLOWED = 405,
    HTTP_ROUTE_FAILED = 500,
    HTTP_ROUTE_UNSYNCED = 503
};

typedef struct http_route_answer {
    uint16_t status;
    uint8_t allow;
    uint8_t retry;
} http_route_answer;

http_route_answer http_route_status(uint16_t status);
http_route_answer http_route_declaring(void);
bool http_route_complete(const ev_view *view);
core_str_t http_route_path(const ev_view *view, uint32_t path_bytes);
http_route_answer http_route_endpoint(const ev_view *view, core_str_t path, uint8_t verb);
void http_route_send(ev_out *out, uint64_t conn, http_route_answer answer);

#endif
