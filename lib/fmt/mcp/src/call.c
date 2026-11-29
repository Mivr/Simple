#include "lib/fmt/mcp/src/internal.h"

static const mcp_tool_t *tool_named(const mcp_server_t *srv, core_str_t name) {
    for (size_t k = 0; k < srv->n_tools; k++) {
        if (core_str_eq(srv->tools[k].name, name)) {
            return &srv->tools[k];
        }
    }
    return NULL;
}

static bool arguments_absent_or_object(const json_value_t *args) {
    return args == NULL || json_type(args) == JSON_OBJECT;
}

static void write_text_result(mcpi_call_t *c, bool is_error) {
    json_writer_t *w = c->w;
    jsonrpc_result_begin(w, &c->req.id);
    json_w_begin_object(w);
    mcpi_key(w, "content");
    json_w_begin_array(w);
    json_w_begin_object(w);
    mcpi_key_str(w, "type", mcpi_s("text"));
    mcpi_key_str(w, "text", core_buf_str(c->text));
    json_w_end_object(w);
    json_w_end_array(w);
    mcpi_key(w, "isError");
    json_w_bool(w, is_error);
    if (c->era == MCPI_MODERN) {
        mcpi_key_str(w, "resultType", mcpi_s("complete"));
    }
    json_w_end_object(w);
    jsonrpc_result_end(w);
    c->status = MCPI_HTTP_OK;
}

static void run_tool(mcpi_call_t *c, const mcp_tool_t *t, const json_value_t *args) {
    bool is_error = false;
    if (t->call == NULL || !t->call(c->srv->tool_ctx, args, c->text, &is_error) || core_buf_overflow(c->text)) {
        c->internal_failure = true;
        return;
    }
    write_text_result(c, is_error);
}

void mcpi_tools_call(mcpi_call_t *c) {
    core_str_t name = {NULL, 0};
    const mcp_tool_t *t;
    const json_value_t *args = json_obj_get(c->req.params, mcpi_s("arguments"));
    if (!json_get_str(json_obj_get(c->req.params, mcpi_s("name")), &name)) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Invalid params: name must be a string");
        return;
    }
    t = tool_named(c->srv, name);
    if (t == NULL) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Unknown tool");
        return;
    }
    if (!arguments_absent_or_object(args)) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Invalid params: arguments must be an object");
        return;
    }
    run_tool(c, t, args);
}
