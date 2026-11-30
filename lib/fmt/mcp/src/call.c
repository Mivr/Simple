#include "lib/fmt/mcp/src/internal.h"

bool mcpi_tool_named(const mcp_server_t *srv, core_str_t name, mcpi_found_t *found) {
    for (size_t s = 0; s < srv->n_toolsets; s++) {
        const mcp_toolset_t *set = &srv->toolsets[s];
        for (size_t k = 0; k < set->n_tools; k++) {
            if (core_str_eq(set->tools[k].name, name)) {
                *found = (mcpi_found_t){s, k, &set->tools[k], set->ctx};
                return true;
            }
        }
    }
    return false;
}

static bool arguments_absent_or_object(const json_value_t *args) {
    return args == NULL || json_type(args) == JSON_OBJECT;
}

void mcpi_write_text_result(mcpi_call_t *c, bool is_error) {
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

static void run_tool(mcpi_call_t *c, const mcpi_found_t *f, const json_value_t *args) {
    bool is_error = false;
    if (f->row->call == NULL || !f->row->call(f->ctx, args, c->text, &is_error) || core_buf_overflow(c->text)) {
        c->internal_failure = true;
        return;
    }
    mcpi_write_text_result(c, is_error);
}

void mcpi_admit_and_run(mcpi_call_t *c, const mcpi_found_t *f, const json_value_t *args) {
    bool admitted = c->srv->admit == NULL || c->srv->admit(c->srv->admit_ctx, f->toolset, f->tool, c->text);
    if (core_buf_overflow(c->text)) {
        c->internal_failure = true;
        return;
    }
    if (!admitted) {
        mcpi_write_text_result(c, true);
        return;
    }
    core_buf_truncate(c->text, 0);
    run_tool(c, f, args);
}

void mcpi_tools_call(mcpi_call_t *c) {
    core_str_t name = {NULL, 0};
    mcpi_found_t found = {0, 0, NULL, NULL};
    const json_value_t *args = json_obj_get(c->req.params, mcpi_s("arguments"));
    if (!json_get_str(json_obj_get(c->req.params, mcpi_s("name")), &name)) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Invalid params: name must be a string");
        return;
    }
    if (c->srv->n_families > 0) {
        mcpi_family_call(c, name, args);
        return;
    }
    if (!mcpi_tool_named(c->srv, name, &found)) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Unknown tool");
        return;
    }
    if (!arguments_absent_or_object(args)) {
        mcpi_rpc_error(c, MCPI_INVALID_PARAMS, "Invalid params: arguments must be an object");
        return;
    }
    mcpi_admit_and_run(c, &found, args);
}
