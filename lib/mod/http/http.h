#ifndef LIB_MOD_HTTP_HTTP_H
#define LIB_MOD_HTTP_HTTP_H

#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { HTTP_ROUTE_ANSWER_BYTES = 512 };

typedef struct http_route_scratch {
    char answer[HTTP_ROUTE_ANSWER_BYTES];
} http_route_scratch;

extern const ev_module http_module;

#endif
