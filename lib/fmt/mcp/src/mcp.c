#include "lib/fmt/mcp/src/internal.h"

static bool str_valid(core_str_t s) { return s.ptr != NULL || s.len == 0; }

static bool buf_fresh(const core_buf_t *b) { return b != NULL && core_buf_len(b) == 0 && !core_buf_overflow(b); }

static bool tool_valid(const mcp_tool_t *t) {
    return str_valid(t->name) && str_valid(t->title) && str_valid(t->description) && str_valid(t->input_schema);
}

static bool server_valid(const mcp_server_t *srv) {
    if (!str_valid(srv->name) || !str_valid(srv->version) || !str_valid(srv->instructions)) {
        return false;
    }
    if (srv->tools == NULL && srv->n_tools > 0) {
        return false;
    }
    for (size_t k = 0; k < srv->n_tools; k++) {
        if (!tool_valid(&srv->tools[k])) {
            return false;
        }
    }
    return true;
}

static bool input_valid(const mcp_in_t *in) {
    return str_valid(in->protocol_version) && str_valid(in->method) && str_valid(in->name) && str_valid(in->body);
}

static bool arguments_valid(const mcp_server_t *srv, const mcp_in_t *in, const core_arena_t *scratch,
                            const core_buf_t *text, const core_buf_t *body, const mcp_out_t *out) {
    if (srv == NULL || in == NULL || scratch == NULL || out == NULL || text == body) {
        return false;
    }
    return buf_fresh(text) && buf_fresh(body) && server_valid(srv) && input_valid(in);
}

static bool refuse(core_buf_t *body, mcp_out_t *out) {
    if (body != NULL) {
        core_buf_truncate(body, 0);
    }
    if (out != NULL) {
        out->status = MCPI_HTTP_INTERNAL;
        out->has_body = false;
    }
    return false;
}

static bool arena_exhausted_by(core_arena_t *scratch, core_str_t body) {
    const json_value_t *root = NULL;
    json_limits_t lim = json_limits_default();
    return json_parse(scratch, body, &lim, &root, NULL) == JSON_E_NOMEM;
}

static bool request_parsed(mcpi_call_t *c) {
    jsonrpc_rc_t rc = jsonrpc_parse(c->scratch, c->in->body, &c->req);
    if (rc == JSONRPC_OK) {
        return true;
    }
    if (rc == JSONRPC_PARSE_ERROR && arena_exhausted_by(c->scratch, c->in->body)) {
        c->internal_failure = true;
        return false;
    }
    mcpi_reject(c, MCPI_HTTP_BAD_REQUEST, rc, rc == JSONRPC_PARSE_ERROR ? "Parse error" : "Invalid Request");
    return false;
}

static void dispatch_modern(mcpi_call_t *c) {
    if (mcpi_method_is(c, "server/discover")) {
        mcpi_discover(c);
    } else if (mcpi_method_is(c, "tools/list")) {
        mcpi_tools_list(c);
    } else if (mcpi_method_is(c, "tools/call")) {
        mcpi_tools_call(c);
    } else {
        mcpi_rpc_error(c, MCPI_METHOD_NOT_FOUND, "Method not found");
    }
}

static void dispatch_legacy(mcpi_call_t *c) {
    if (mcpi_method_is(c, "ping")) {
        mcpi_ping(c);
    } else if (mcpi_method_is(c, "tools/list")) {
        mcpi_tools_list(c);
    } else if (mcpi_method_is(c, "tools/call")) {
        mcpi_tools_call(c);
    } else {
        mcpi_rpc_error(c, MCPI_METHOD_NOT_FOUND, "Method not found");
    }
}

static void respond(mcpi_call_t *c) {
    if (!request_parsed(c)) {
        return;
    }
    if (c->req.id.kind == JSONRPC_ID_NONE) {
        c->status = MCPI_HTTP_ACCEPTED;
        return;
    }
    if (mcpi_method_is(c, "initialize")) {
        mcpi_initialize(c);
        return;
    }
    c->era = mcpi_era_of(c->in, &c->req);
    if (c->era == MCPI_LEGACY) {
        dispatch_legacy(c);
    } else if (mcpi_modern_admits(c)) {
        dispatch_modern(c);
    }
}

static bool answer_internal_error(mcpi_call_t *c, core_buf_t *body, mcp_out_t *out) {
    core_buf_truncate(body, 0);
    if (!json_w_init(c->w, body)) {
        return refuse(body, out);
    }
    jsonrpc_error(c->w, &c->req.id, MCPI_INTERNAL_ERROR, mcpi_s("Internal error"), NULL, 0);
    if (!json_w_done(c->w)) {
        return refuse(body, out);
    }
    out->status = MCPI_HTTP_INTERNAL;
    out->has_body = true;
    return true;
}

static bool finish(mcpi_call_t *c, core_buf_t *body, mcp_out_t *out) {
    if (core_buf_overflow(body)) {
        return refuse(body, out);
    }
    if (c->internal_failure || (c->status != MCPI_HTTP_ACCEPTED && !json_w_done(c->w))) {
        return answer_internal_error(c, body, out);
    }
    out->status = c->status;
    out->has_body = c->status != MCPI_HTTP_ACCEPTED;
    return true;
}

static void call_init(mcpi_call_t *c, const mcp_server_t *srv, const mcp_in_t *in, core_arena_t *scratch,
                      core_buf_t *text, json_writer_t *w) {
    c->srv = srv;
    c->in = in;
    c->scratch = scratch;
    c->text = text;
    c->w = w;
    c->era = MCPI_LEGACY;
    c->status = MCPI_HTTP_INTERNAL;
    c->internal_failure = false;
}

bool mcp_handle(const mcp_server_t *srv, const mcp_in_t *in, core_arena_t *scratch, core_buf_t *text_scratch,
                core_buf_t *body, mcp_out_t *out) {
    json_writer_t w;
    mcpi_call_t c;
    size_t mark;
    bool answered;
    if (!arguments_valid(srv, in, scratch, text_scratch, body, out) || !json_w_init(&w, body)) {
        return refuse(body, out);
    }
    mark = core_arena_mark(scratch);
    call_init(&c, srv, in, scratch, text_scratch, &w);
    respond(&c);
    answered = finish(&c, body, out);
    if (!core_arena_reset_to(scratch, mark)) {
        return refuse(body, out);
    }
    return answered;
}
