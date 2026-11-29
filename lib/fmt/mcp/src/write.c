#include "lib/fmt/mcp/src/internal.h"

core_str_t mcpi_s(const char *c) { return core_str_from_cstr(c); }

bool mcpi_method_is(const mcpi_call_t *c, const char *method) { return core_str_eq(c->req.method, mcpi_s(method)); }

void mcpi_key(json_writer_t *w, const char *key) { json_w_key(w, mcpi_s(key)); }

void mcpi_key_str(json_writer_t *w, const char *key, core_str_t value) {
    mcpi_key(w, key);
    json_w_string(w, value);
}

void mcpi_key_str_if_any(json_writer_t *w, const char *key, core_str_t value) {
    if (value.len > 0) {
        mcpi_key_str(w, key, value);
    }
}

void mcpi_reject(mcpi_call_t *c, uint16_t status, int32_t code, const char *message) {
    jsonrpc_error(c->w, &c->req.id, code, mcpi_s(message), NULL, 0);
    c->status = status;
}

void mcpi_reject_version(mcpi_call_t *c) {
    size_t n = 0;
    const core_str_t *served = mcpi_versions(&n);
    jsonrpc_error(c->w, &c->req.id, MCPI_UNSUPPORTED_VERSION, mcpi_s("Unsupported protocol version"), served, n);
    c->status = MCPI_HTTP_BAD_REQUEST;
}

static uint16_t rpc_status(const mcpi_call_t *c, int32_t code) {
    if (c->era == MCPI_LEGACY) {
        return MCPI_HTTP_OK;
    }
    return code == MCPI_METHOD_NOT_FOUND ? MCPI_HTTP_NOT_FOUND : MCPI_HTTP_BAD_REQUEST;
}

void mcpi_rpc_error(mcpi_call_t *c, int32_t code, const char *message) {
    mcpi_reject(c, rpc_status(c, code), code, message);
}
