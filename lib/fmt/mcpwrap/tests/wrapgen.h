#ifndef LIB_FMT_MCPWRAP_TESTS_WRAPGEN_H
#define LIB_FMT_MCPWRAP_TESTS_WRAPGEN_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/mcp/mcp.h"

enum { WRAPGEN_BODY = 16384, WRAPGEN_NAME = 64 };

typedef struct wrapgen {
    uint64_t state;
    char body_storage[WRAPGEN_BODY];
    core_buf_t body;
    const char *method;
    mcp_in_t request;
} wrapgen;

void wrapgen_make(wrapgen *gen, uint64_t seed);

#endif
