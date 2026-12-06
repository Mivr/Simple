#include "lib/fmt/mcp/src/internal.h"

static const json_value_t *meta_of(const jsonrpc_req_t *req) { return json_obj_get(req->params, mcpi_s("_meta")); }

static const json_value_t *meta_version(const jsonrpc_req_t *req) {
    return json_obj_get(meta_of(req), mcpi_s("io.modelcontextprotocol/protocolVersion"));
}

static const json_value_t *meta_capabilities(const jsonrpc_req_t *req) {
    return json_obj_get(meta_of(req), mcpi_s("io.modelcontextprotocol/clientCapabilities"));
}

static bool header_present(core_str_t h) { return h.ptr != NULL; }

mcpi_era_t mcpi_era_of(const mcp_in_t *in, const jsonrpc_req_t *req) {
    if (meta_version(req) != NULL) {
        return MCPI_MODERN;
    }
    if (header_present(in->protocol_version) && !mcpi_version_legacy(in->protocol_version)) {
        return MCPI_MODERN;
    }
    return MCPI_LEGACY;
}

static bool routing_headers_present(const mcpi_call_t *c) {
    if (!header_present(c->in->method)) {
        return false;
    }
    return !mcpi_method_is(c, "tools/call") || header_present(c->in->name);
}

static bool headers_agree_with_body(const mcpi_call_t *c) {
    core_str_t tool = {NULL, 0};
    if (!core_str_eq(c->in->method, c->req.method)) {
        return false;
    }
    if (!mcpi_method_is(c, "tools/call")) {
        return true;
    }
    return json_get_str(json_obj_get(c->req.params, mcpi_s("name")), &tool) && mcpi_header_names(c->in->name, tool);
}

static bool meta_complete(const mcpi_call_t *c) {
    return json_type(meta_version(&c->req)) == JSON_STRING && json_type(meta_capabilities(&c->req)) == JSON_OBJECT;
}

static bool meta_version_is_header_version(const mcpi_call_t *c, core_str_t *version) {
    return json_get_str(meta_version(&c->req), version) && core_str_eq(*version, c->in->protocol_version);
}

typedef enum admission_t {
    ADMITTED = 0,
    HEADER_MISSING,
    VERSION_NOT_SERVED,
    HEADER_DIFFERS_FROM_BODY,
    META_INCOMPLETE
} admission_t;

static admission_t modern_admission(const mcpi_call_t *c) {
    core_str_t version = {NULL, 0};
    if (!header_present(c->in->protocol_version)) {
        return HEADER_MISSING;
    }
    if (!mcpi_version_served(c->in->protocol_version)) {
        return VERSION_NOT_SERVED;
    }
    if (!routing_headers_present(c)) {
        return HEADER_MISSING;
    }
    if (!headers_agree_with_body(c)) {
        return HEADER_DIFFERS_FROM_BODY;
    }
    if (!meta_complete(c)) {
        return META_INCOMPLETE;
    }
    if (!meta_version_is_header_version(c, &version)) {
        return HEADER_DIFFERS_FROM_BODY;
    }
    return mcpi_version_modern(version) ? ADMITTED : VERSION_NOT_SERVED;
}

bool mcpi_modern_admits(mcpi_call_t *c) {
    switch (modern_admission(c)) {
    case ADMITTED: return true;
    case HEADER_MISSING:
        mcpi_reject(c, MCPI_HTTP_BAD_REQUEST, MCPI_HEADER_MISMATCH, "Header mismatch: a required header is missing");
        return false;
    case VERSION_NOT_SERVED: mcpi_reject_version(c); return false;
    case HEADER_DIFFERS_FROM_BODY:
        mcpi_reject(c, MCPI_HTTP_BAD_REQUEST, MCPI_HEADER_MISMATCH, "Header mismatch: a header differs from the body");
        return false;
    default:
        mcpi_reject(c, MCPI_HTTP_BAD_REQUEST, MCPI_INVALID_PARAMS, "Invalid params: _meta lacks a required field");
        return false;
    }
}
