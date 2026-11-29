#include "lib/fmt/jsonrpc/jsonrpc.h"

static const core_str_t k_jsonrpc = {"jsonrpc", 7};
static const core_str_t k_version = {"2.0", 3};
static const core_str_t k_id = {"id", 2};
static const core_str_t k_method = {"method", 6};
static const core_str_t k_params = {"params", 6};
static const core_str_t k_result = {"result", 6};
static const core_str_t k_error = {"error", 5};
static const core_str_t k_code = {"code", 4};
static const core_str_t k_message = {"message", 7};
static const core_str_t k_data = {"data", 4};
static const core_str_t k_supported = {"supported", 9};

static void id_clear(jsonrpc_id_t *id) {
    id->kind = JSONRPC_ID_NONE;
    id->i = 0;
    id->s = (core_str_t){NULL, 0};
}

static void method_and_params_clear(jsonrpc_req_t *out) {
    out->method = (core_str_t){NULL, 0};
    out->params = NULL;
}

static bool id_absent_or_read(const json_value_t *root, jsonrpc_id_t *id) {
    const json_value_t *v = json_obj_get(root, k_id);
    core_str_t s = {NULL, 0};
    int64_t i = 0;
    if (v == NULL) {
        return true;
    }
    if (json_type(v) == JSON_STRING && json_get_str(v, &s)) {
        id->kind = JSONRPC_ID_STR;
        id->s = s;
        return true;
    }
    if (json_type(v) == JSON_NUMBER && json_get_i64(v, &i)) {
        id->kind = JSONRPC_ID_INT;
        id->i = i;
        return true;
    }
    return false;
}

static bool version_is_2_0(const json_value_t *root) {
    core_str_t v = {NULL, 0};
    return json_get_str(json_obj_get(root, k_jsonrpc), &v) && core_str_eq(v, k_version);
}

static bool params_absent_or_structured(const json_value_t *params) {
    json_type_t t = json_type(params);
    return params == NULL || t == JSON_OBJECT || t == JSON_ARRAY;
}

static bool method_and_params_read(const json_value_t *root, jsonrpc_req_t *out) {
    const json_value_t *params = json_obj_get(root, k_params);
    core_str_t method = {NULL, 0};
    if (!version_is_2_0(root) || !json_get_str(json_obj_get(root, k_method), &method)) {
        return false;
    }
    if (!params_absent_or_structured(params)) {
        return false;
    }
    out->method = method;
    out->params = params;
    return true;
}

jsonrpc_rc_t jsonrpc_parse(core_arena_t *scratch, core_str_t body, jsonrpc_req_t *out) {
    const json_value_t *root = NULL;
    json_limits_t lim = json_limits_default();
    if (out == NULL) {
        return JSONRPC_PARSE_ERROR;
    }
    id_clear(&out->id);
    method_and_params_clear(out);
    if (scratch == NULL || json_parse(scratch, body, &lim, &root, NULL) != JSON_OK) {
        return JSONRPC_PARSE_ERROR;
    }
    if (json_type(root) != JSON_OBJECT) {
        return JSONRPC_INVALID_REQUEST;
    }
    if (!id_absent_or_read(root, &out->id)) {
        id_clear(&out->id);
        return JSONRPC_INVALID_REQUEST;
    }
    return method_and_params_read(root, out) ? JSONRPC_OK : JSONRPC_INVALID_REQUEST;
}

static void write_id_value(json_writer_t *w, const jsonrpc_id_t *id) {
    if (id != NULL && id->kind == JSONRPC_ID_INT) {
        json_w_i64(w, id->i);
    } else if (id != NULL && id->kind == JSONRPC_ID_STR) {
        json_w_string(w, id->s);
    } else {
        json_w_null(w);
    }
}

static void write_envelope_head(json_writer_t *w, const jsonrpc_id_t *id) {
    json_w_begin_object(w);
    json_w_key(w, k_jsonrpc);
    json_w_string(w, k_version);
    json_w_key(w, k_id);
    write_id_value(w, id);
}

void jsonrpc_result_begin(json_writer_t *w, const jsonrpc_id_t *id) {
    write_envelope_head(w, id);
    json_w_key(w, k_result);
}

void jsonrpc_result_end(json_writer_t *w) { json_w_end_object(w); }

static void write_data_supported(json_writer_t *w, const core_str_t *supported, size_t n) {
    if (supported == NULL || n == 0) {
        return;
    }
    json_w_key(w, k_data);
    json_w_begin_object(w);
    json_w_key(w, k_supported);
    json_w_begin_array(w);
    for (size_t k = 0; k < n; k++) {
        json_w_string(w, supported[k]);
    }
    json_w_end_array(w);
    json_w_end_object(w);
}

void jsonrpc_error(json_writer_t *w, const jsonrpc_id_t *id, int32_t code, core_str_t message,
                   const core_str_t *data_supported, size_t n_supported) {
    write_envelope_head(w, id);
    json_w_key(w, k_error);
    json_w_begin_object(w);
    json_w_key(w, k_code);
    json_w_i64(w, (int64_t)code);
    json_w_key(w, k_message);
    json_w_string(w, message);
    write_data_supported(w, data_supported, n_supported);
    json_w_end_object(w);
    json_w_end_object(w);
}
