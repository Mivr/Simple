#include "lib/fmt/mcpwrap/src/mcpwrap_internal.h"

typedef enum id_outcome { ID_WRITTEN = 0, ID_TOO_LONG, ID_UNWRITTEN } id_outcome;

static const char id_key[] = "id";

static bool route_usable(const mcpwrap_server *server, const mcp_in_t *request, const mcpwrap_out *out) {
    if (server == NULL || request == NULL || out == NULL || out->arena == NULL) {
        return false;
    }
    if (!mcpwrap_buffer_fresh(out->text) || !mcpwrap_buffer_fresh(out->body)) {
        return false;
    }
    return mcpwrap_buffer_fresh(out->args) && mcpwrap_buffer_fresh(out->id_text) && mcpwrap_view_sound(server);
}

static mcpwrap_rc failed(mcpwrap_out *out) {
    mcpwrap_refuse(out);
    return MCPWRAP_FAILED;
}

static bool action_of_tool(const mcp_server_t *view, mcpwrap_out *out) {
    core_str_t tool = view->toolsets[out->toolset].tools[out->tool].name;
    for (size_t family = 0; family < view->n_families; family++) {
        const mcp_family_t *row = &view->families[family];
        for (size_t action = 0; action < row->n_actions && action < MCPWRAP_ACTIONS; action++) {
            if (core_str_eq(row->actions[action].tool, tool)) {
                out->family = (uint16_t)family;
                out->action = (uint16_t)action;
                return true;
            }
        }
    }
    return false;
}

static bool tool_known(const mcp_server_t *view, const mcpwrap_out *out) {
    return out->toolset < view->n_toolsets && out->tool < view->toolsets[out->toolset].n_tools;
}

static id_outcome id_copied(const json_value_t *identity, core_buf_t *measure, core_buf_t *target) {
    if (!json_write(measure, identity)) {
        return core_buf_overflow(measure) ? ID_TOO_LONG : ID_UNWRITTEN;
    }
    if (core_buf_len(measure) > MCPWRAP_ID_MAX) {
        return ID_TOO_LONG;
    }
    core_buf_put_str(target, core_buf_str(measure));
    return core_buf_overflow(target) ? ID_UNWRITTEN : ID_WRITTEN;
}

static id_outcome id_written(core_str_t body, mcpwrap_out *out) {
    char storage[MCPWRAP_ID_MAX + 2];
    core_buf_t measure;
    const json_value_t *root = NULL;
    size_t mark = core_arena_mark(out->arena);
    id_outcome outcome = ID_UNWRITTEN;
    if (core_buf_init(&measure, storage, sizeof storage) && json_parse(out->arena, body, NULL, &root, NULL) == JSON_OK) {
        outcome = id_copied(json_obj_get(root, (core_str_t){id_key, sizeof id_key - 1u}), &measure, out->id_text);
    }
    if (!core_arena_reset_to(out->arena, mark)) {
        return ID_UNWRITTEN;
    }
    return outcome;
}

static mcpwrap_rc routed(const mcpwrap_server *server, const mcp_in_t *request, mcpwrap_out *out) {
    id_outcome outcome = ID_UNWRITTEN;
    if (server->work.failed != 0 || !tool_known(&server->server, out) || !action_of_tool(&server->server, out)) {
        return failed(out);
    }
    outcome = id_written(request->body, out);
    if (outcome == ID_TOO_LONG) {
        return mcpwrap_bad_id(out) ? MCPWRAP_ANSWERED : MCPWRAP_FAILED;
    }
    if (outcome != ID_WRITTEN) {
        return failed(out);
    }
    core_buf_truncate(out->body, 0);
    out->status = (mcp_out_t){0, false};
    return MCPWRAP_CALL;
}

mcpwrap_rc mcpwrap_route(mcpwrap_server *server, const mcp_in_t *request, mcpwrap_out *out) {
    bool handled = false;
    if (!route_usable(server, request, out)) {
        return failed(out);
    }
    mcpwrap_start(server, MCPWRAP_PHASE_ROUTE, out);
    handled = mcp_handle(&server->server, request, out->arena, out->text, out->body, &out->status);
    server->work.phase = MCPWRAP_PHASE_IDLE;
    if (!handled) {
        return failed(out);
    }
    if (server->work.captured == 0) {
        return MCPWRAP_ANSWERED;
    }
    return routed(server, request, out);
}
