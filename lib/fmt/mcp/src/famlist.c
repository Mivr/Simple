#include "lib/fmt/mcp/src/internal.h"

enum { ESCAPE_GROWTH = 3, TEXT_SLACK = 2 };

static const mcp_tool_t *tool_of(const mcp_server_t *srv, const mcp_action_t *action) {
    mcpi_found_t found = {0, 0, NULL, NULL};
    return mcpi_tool_named(srv, action->tool, &found) ? found.row : NULL;
}

uint8_t mcpi_family_flags(const mcp_server_t *srv, const mcp_family_t *family) {
    bool all_read_only = true;
    bool any_destructive = false;
    bool all_idempotent = true;
    for (size_t index = 0; index < family->n_actions; index++) {
        const mcp_tool_t *tool = tool_of(srv, &family->actions[index]);
        uint8_t flags = tool == NULL ? 0u : tool->flags;
        all_read_only = all_read_only && flags == MCP_TOOL_READ_ONLY;
        any_destructive = any_destructive || (flags & MCP_TOOL_DESTRUCTIVE) != 0;
        all_idempotent = all_idempotent && (flags == MCP_TOOL_READ_ONLY || (flags & MCP_TOOL_IDEMPOTENT) != 0);
    }
    if (all_read_only) {
        return MCP_TOOL_READ_ONLY;
    }
    return (uint8_t)((any_destructive ? MCP_TOOL_DESTRUCTIVE : 0) | (all_idempotent ? MCP_TOOL_IDEMPOTENT : 0));
}

static bool parse_members(mcpi_call_t *call, const mcp_family_t *family, const json_value_t ***schemas,
                          size_t *text_cap) {
    const json_value_t **parsed =
        core_arena_alloc(call->scratch, sizeof(*parsed) * family->n_actions, _Alignof(const json_value_t *));
    size_t longest = 0;
    if (parsed == NULL) {
        return false;
    }
    for (size_t index = 0; index < family->n_actions; index++) {
        const mcp_tool_t *tool = tool_of(call->srv, &family->actions[index]);
        if (tool == NULL || !mcpi_parse_schema(call->scratch, tool->input_schema, &parsed[index])) {
            return false;
        }
        longest = tool->input_schema.len > longest ? tool->input_schema.len : longest;
    }
    *schemas = parsed;
    *text_cap = ESCAPE_GROWTH * longest + TEXT_SLACK;
    return true;
}

static bool write_family(mcpi_call_t *call, const mcp_family_t *family) {
    json_writer_t *writer = call->w;
    const json_value_t **schemas = NULL;
    core_str_t description = {NULL, 0};
    size_t text_cap = 0;
    if (!parse_members(call, family, &schemas, &text_cap) ||
        !mcpi_family_description(call->scratch, family, schemas, &description)) {
        return false;
    }
    json_w_begin_object(writer);
    mcpi_key_str(writer, "name", family->name);
    mcpi_key_str_if_any(writer, "title", family->title);
    mcpi_key_str(writer, "description", description);
    mcpi_key(writer, "inputSchema");
    if (!mcpi_family_schema(writer, call->scratch, family, schemas, text_cap)) {
        return false;
    }
    mcpi_write_annotations(writer, mcpi_family_flags(call->srv, family));
    json_w_end_object(writer);
    return json_w_ok(writer);
}

void mcpi_families_list(mcpi_call_t *call) {
    for (size_t index = 0; index < call->srv->n_families; index++) {
        size_t mark = core_arena_mark(call->scratch);
        bool written = write_family(call, &call->srv->families[index]);
        if (!core_arena_reset_to(call->scratch, mark) || !written) {
            call->internal_failure = true;
            return;
        }
    }
}
