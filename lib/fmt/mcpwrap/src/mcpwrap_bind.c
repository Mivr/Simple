#include "lib/fmt/mcpwrap/src/mcpwrap_internal.h"

static bool admit_and_record(void *context, size_t toolset, size_t tool, core_buf_t *text) {
    mcpwrap_work *work = context;
    (void)text;
    if (work != NULL && work->out != NULL && work->phase == MCPWRAP_PHASE_ROUTE) {
        work->out->toolset = toolset < MCPWRAP_TOOLSETS ? (uint16_t)toolset : UINT16_MAX;
        work->out->tool = tool < MCPWRAP_TOOLS ? (uint16_t)tool : UINT16_MAX;
    }
    return true;
}

static bool capture_arguments(mcpwrap_work *work, const json_value_t *args) {
    work->captured = 1;
    if (!json_write(work->out->args, args)) {
        work->failed = 1;
        return false;
    }
    return true;
}

static bool give_reply(mcpwrap_work *work, core_buf_t *text, bool *is_error) {
    work->captured = 1;
    if (work->failed != 0) {
        return false;
    }
    core_buf_put_str(text, work->text);
    *is_error = work->is_error != 0;
    return !core_buf_overflow(text);
}

static bool wrapped_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    mcpwrap_work *work = context;
    if (work == NULL || work->out == NULL) {
        return false;
    }
    if (work->phase == MCPWRAP_PHASE_ROUTE) {
        return capture_arguments(work, args);
    }
    return work->phase == MCPWRAP_PHASE_ANSWER && give_reply(work, text, is_error);
}

void mcpwrap_bind(mcpwrap_server *server) {
    if (server == NULL) {
        return;
    }
    for (size_t index = 0; index < MCPWRAP_TOOLS; index++) {
        server->tools[index].call = wrapped_tool;
    }
    for (size_t index = 0; index < MCPWRAP_TOOLSETS; index++) {
        server->toolsets[index].ctx = &server->work;
    }
    server->server.admit = admit_and_record;
    server->server.admit_ctx = &server->work;
}

static bool tools_inside(const mcpwrap_server *server, const mcp_toolset_t *toolset) {
    if (toolset->n_tools == 0) {
        return true;
    }
    for (size_t start = 0; toolset->n_tools <= MCPWRAP_TOOLS && start + toolset->n_tools <= MCPWRAP_TOOLS; start++) {
        if (toolset->tools == &server->tools[start]) {
            return true;
        }
    }
    return false;
}

bool mcpwrap_view_sound(const mcpwrap_server *server) {
    const mcp_server_t *view = &server->server;
    if (view->n_toolsets > MCPWRAP_TOOLSETS || view->n_families > MCPWRAP_FAMILIES) {
        return false;
    }
    if ((view->n_toolsets > 0 && view->toolsets != server->toolsets) ||
        (view->n_families > 0 && view->families != server->families)) {
        return false;
    }
    for (size_t index = 0; index < view->n_toolsets; index++) {
        if (!tools_inside(server, &server->toolsets[index])) {
            return false;
        }
    }
    return true;
}

bool mcpwrap_buffer_fresh(const core_buf_t *buffer) {
    return buffer != NULL && core_buf_len(buffer) == 0 && !core_buf_overflow(buffer);
}

void mcpwrap_start(mcpwrap_server *server, uint8_t phase, mcpwrap_out *out) {
    mcpwrap_bind(server);
    server->work = (mcpwrap_work){phase, 0, 0, 0, 0, {NULL, 0}, out};
    out->toolset = UINT16_MAX;
    out->tool = UINT16_MAX;
    out->family = UINT16_MAX;
    out->action = UINT16_MAX;
}

bool mcpwrap_refuse(mcpwrap_out *out) {
    if (out == NULL) {
        return false;
    }
    if (out->body != NULL) {
        core_buf_truncate(out->body, 0);
    }
    out->status = (mcp_out_t){MCPWRAP_STATUS_INTERNAL, false};
    return false;
}
