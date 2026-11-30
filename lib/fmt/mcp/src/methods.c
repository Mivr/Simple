#include "lib/fmt/mcp/src/internal.h"

static const int64_t k_discover_ttl_ms = 3600000;
static const int64_t k_tools_list_ttl_ms = 300000;

static void begin_result_object(mcpi_call_t *c) {
    jsonrpc_result_begin(c->w, &c->req.id);
    json_w_begin_object(c->w);
}

static void end_result_object(mcpi_call_t *c) {
    json_w_end_object(c->w);
    jsonrpc_result_end(c->w);
    c->status = MCPI_HTTP_OK;
}

static void write_tools_capability(json_writer_t *w) {
    mcpi_key(w, "capabilities");
    json_w_begin_object(w);
    mcpi_key(w, "tools");
    json_w_begin_object(w);
    json_w_end_object(w);
    json_w_end_object(w);
}

static void write_server_info(json_writer_t *w, const char *key, const mcp_server_t *srv) {
    mcpi_key(w, key);
    json_w_begin_object(w);
    mcpi_key_str(w, "name", srv->name);
    mcpi_key_str(w, "version", srv->version);
    json_w_end_object(w);
}

static void write_cache_hints(json_writer_t *w, int64_t ttl_ms) {
    mcpi_key_str(w, "resultType", mcpi_s("complete"));
    mcpi_key(w, "ttlMs");
    json_w_i64(w, ttl_ms);
    mcpi_key_str(w, "cacheScope", mcpi_s("public"));
}

void mcpi_initialize(mcpi_call_t *c) {
    json_writer_t *w = c->w;
    begin_result_object(c);
    mcpi_key_str(w, "protocolVersion", mcpi_version_for_initialize(c->req.params));
    write_tools_capability(w);
    write_server_info(w, "serverInfo", c->srv);
    mcpi_key_str_if_any(w, "instructions", c->srv->instructions);
    end_result_object(c);
}

static void write_supported_versions(json_writer_t *w) {
    size_t n = 0;
    const core_str_t *served = mcpi_versions(&n);
    mcpi_key(w, "supportedVersions");
    json_w_begin_array(w);
    for (size_t k = 0; k < n; k++) {
        json_w_string(w, served[k]);
    }
    json_w_end_array(w);
}

void mcpi_discover(mcpi_call_t *c) {
    json_writer_t *w = c->w;
    begin_result_object(c);
    write_supported_versions(w);
    write_tools_capability(w);
    mcpi_key(w, "_meta");
    json_w_begin_object(w);
    write_server_info(w, "io.modelcontextprotocol/serverInfo", c->srv);
    json_w_end_object(w);
    mcpi_key_str_if_any(w, "instructions", c->srv->instructions);
    write_cache_hints(w, k_discover_ttl_ms);
    end_result_object(c);
}

void mcpi_ping(mcpi_call_t *c) {
    begin_result_object(c);
    end_result_object(c);
}

static void write_hint(json_writer_t *w, const char *key, bool value) {
    mcpi_key(w, key);
    json_w_bool(w, value);
}

void mcpi_write_annotations(json_writer_t *w, uint8_t flags) {
    mcpi_key(w, "annotations");
    json_w_begin_object(w);
    write_hint(w, "readOnlyHint", flags == MCP_TOOL_READ_ONLY);
    if (flags != MCP_TOOL_READ_ONLY) {
        write_hint(w, "destructiveHint", (flags & MCP_TOOL_DESTRUCTIVE) != 0);
        write_hint(w, "idempotentHint", (flags & MCP_TOOL_IDEMPOTENT) != 0);
    }
    json_w_end_object(w);
}

static bool write_tool(mcpi_call_t *c, const mcp_tool_t *t) {
    json_writer_t *w = c->w;
    bool schema_ok;
    json_w_begin_object(w);
    mcpi_key_str(w, "name", t->name);
    mcpi_key_str_if_any(w, "title", t->title);
    mcpi_key_str_if_any(w, "description", t->description);
    mcpi_key(w, "inputSchema");
    schema_ok = mcpi_emit_schema(w, c->scratch, t->input_schema);
    mcpi_write_annotations(w, t->flags);
    json_w_end_object(w);
    return schema_ok;
}

static bool write_toolset(mcpi_call_t *c, const mcp_toolset_t *set) {
    for (size_t k = 0; k < set->n_tools; k++) {
        if (!write_tool(c, &set->tools[k])) {
            return false;
        }
    }
    return true;
}

void mcpi_tools_list(mcpi_call_t *c) {
    begin_result_object(c);
    mcpi_key(c->w, "tools");
    json_w_begin_array(c->w);
    if (c->srv->n_families > 0) {
        mcpi_families_list(c);
    }
    for (size_t s = 0; s < c->srv->n_toolsets && c->srv->n_families == 0; s++) {
        if (!write_toolset(c, &c->srv->toolsets[s])) {
            c->internal_failure = true;
            return;
        }
    }
    if (c->internal_failure) {
        return;
    }
    json_w_end_array(c->w);
    if (c->era == MCPI_MODERN) {
        write_cache_hints(c->w, k_tools_list_ttl_ms);
    }
    end_result_object(c);
}
