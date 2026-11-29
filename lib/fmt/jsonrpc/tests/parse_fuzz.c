#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/jsonrpc/jsonrpc.h"

enum { MAX_INPUT = 8192, REQ_ARENA = 1 << 16, OUT_CAP = 8 * MAX_INPUT, BACK_ARENA = 1 << 18 };

static _Alignas(64) unsigned char g_req_mem[REQ_ARENA];
static _Alignas(64) unsigned char g_back_mem[BACK_ARENA];
static char g_out[OUT_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static void require_same_id(const json_value_t *v, const jsonrpc_id_t *id) {
    core_str_t s = {NULL, 0};
    int64_t i = 0;
    if (id->kind == JSONRPC_ID_INT) {
        require(json_type(v) == JSON_NUMBER && json_get_i64(v, &i) && i == id->i);
    } else if (id->kind == JSONRPC_ID_STR) {
        require(json_get_str(v, &s) && s.len == id->s.len);
        require(s.len == 0 || memcmp(s.ptr, id->s.ptr, s.len) == 0);
    } else {
        require(json_type(v) == JSON_NULL);
    }
}

static const json_value_t *require_parses_back(const core_buf_t *b, const json_writer_t *w) {
    core_arena_t back;
    const json_value_t *root = NULL;
    require(json_w_done(w));
    require(core_arena_init(&back, g_back_mem, sizeof g_back_mem));
    require(json_parse(&back, core_buf_str(b), NULL, &root, NULL) == JSON_OK);
    require(json_type(root) == JSON_OBJECT && json_len(root) == 3);
    return root;
}

static void require_error_echoes(const jsonrpc_id_t *id, jsonrpc_rc_t code, core_str_t method) {
    core_buf_t b;
    json_writer_t w;
    const json_value_t *root;
    int64_t c = 0;
    require(core_buf_init(&b, g_out, sizeof g_out) && json_w_init(&w, &b));
    jsonrpc_error(&w, id, (int32_t)code, method, &method, 1);
    root = require_parses_back(&b, &w);
    require_same_id(json_obj_get(root, core_str_from_cstr("id")), id);
    require(json_get_i64(json_obj_get(json_obj_get(root, core_str_from_cstr("error")), core_str_from_cstr("code")), &c));
    require(c == (int64_t)code);
}

static void require_result_echoes(const jsonrpc_id_t *id, core_str_t method) {
    core_buf_t b;
    json_writer_t w;
    const json_value_t *root;
    core_str_t s = {NULL, 0};
    require(core_buf_init(&b, g_out, sizeof g_out) && json_w_init(&w, &b));
    jsonrpc_result_begin(&w, id);
    json_w_string(&w, method);
    jsonrpc_result_end(&w);
    root = require_parses_back(&b, &w);
    require_same_id(json_obj_get(root, core_str_from_cstr("id")), id);
    require(json_get_str(json_obj_get(root, core_str_from_cstr("result")), &s) && core_str_eq(s, method));
}

static void require_request_shape(const jsonrpc_req_t *r) {
    json_type_t t = json_type(r->params);
    require(r->params == NULL || t == JSON_OBJECT || t == JSON_ARRAY);
    require(r->id.kind == JSONRPC_ID_NONE || r->id.kind == JSONRPC_ID_INT || r->id.kind == JSONRPC_ID_STR);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_arena_t a;
    jsonrpc_req_t r;
    jsonrpc_rc_t rc;
    if (size > MAX_INPUT) {
        return 0;
    }
    require(core_arena_init(&a, g_req_mem, sizeof g_req_mem));
    rc = jsonrpc_parse(&a, (core_str_t){(const char *)data, size}, &r);
    require(rc == JSONRPC_OK || rc == JSONRPC_PARSE_ERROR || rc == JSONRPC_INVALID_REQUEST);
    if (rc == JSONRPC_PARSE_ERROR) {
        require(core_arena_used(&a) == 0 && r.id.kind == JSONRPC_ID_NONE && r.params == NULL);
        return 0;
    }
    require_error_echoes(&r.id, rc == JSONRPC_OK ? JSONRPC_INVALID_REQUEST : rc, r.method);
    if (rc == JSONRPC_OK) {
        require_request_shape(&r);
        require_result_echoes(&r.id, r.method);
    }
    return 0;
}
