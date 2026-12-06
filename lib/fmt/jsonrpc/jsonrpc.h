#ifndef JSONRPC_H
#define JSONRPC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"

typedef enum jsonrpc_id_kind_t { JSONRPC_ID_NONE = 0, JSONRPC_ID_INT, JSONRPC_ID_STR } jsonrpc_id_kind_t;

typedef struct jsonrpc_id_t {
    jsonrpc_id_kind_t kind;
    int64_t i;
    core_str_t s;
} jsonrpc_id_t;

typedef struct jsonrpc_req_t {
    jsonrpc_id_t id;
    core_str_t method;
    const json_value_t *params;
} jsonrpc_req_t;

typedef enum jsonrpc_rc_t {
    JSONRPC_OK = 0,
    JSONRPC_PARSE_ERROR = -32700,
    JSONRPC_INVALID_REQUEST = -32600
} jsonrpc_rc_t;

jsonrpc_rc_t jsonrpc_parse(core_arena_t *scratch, core_str_t body, jsonrpc_req_t *out);

void jsonrpc_result_begin(json_writer_t *w, const jsonrpc_id_t *id);
void jsonrpc_result_end(json_writer_t *w);

void jsonrpc_error(json_writer_t *w, const jsonrpc_id_t *id, int32_t code, core_str_t message,
                   const core_str_t *data_supported, size_t n_supported);
#endif
