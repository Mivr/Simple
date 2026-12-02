#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/fmt/mcpwrap/tests/wrapkit.h"

enum { TOOLSET_COUNT = 3, TOOL_COUNT = 8, FAMILY_COUNT = 3, ACTION_COUNT = 8, FLOOD_BYTES = 40000, SIZE_MOST = 70000 };

bool wrapkit_admission(size_t toolset, size_t tool, core_buf_t *text);
unsigned wrapkit_note_admission(void);

static char calendar_label[] = "calendar";
static char people_label[] = "people";
static char sync_label[] = "sync";

static core_str_t text_of(const char *chars) { return core_str_from_cstr(chars); }

static bool flag_set(const json_value_t *args, const char *key) {
    bool value = false;
    return json_get_bool(json_obj_get(args, text_of(key)), &value) && value;
}

static bool echo_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    *is_error = false;
    core_buf_put_str(text, text_of(context));
    core_buf_put_char(text, ':');
    if (args == NULL) {
        core_buf_put_str(text, text_of("absent"));
        return !core_buf_overflow(text);
    }
    return json_write(text, args);
}

static bool find_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    core_str_t date = {NULL, 0};
    (void)context;
    *is_error = !json_get_str(json_obj_get(args, text_of("date")), &date);
    core_buf_put_str(text, *is_error ? text_of("date is required") : text_of("Events on "));
    core_buf_put_str(text, date);
    return !core_buf_overflow(text);
}

static bool quirk_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    if (flag_set(args, "break")) {
        return false;
    }
    if (flag_set(args, "garble")) {
        *is_error = false;
        core_buf_put_str(text, text_of("garbled \xff\xfe text"));
        return !core_buf_overflow(text);
    }
    return echo_tool(context, args, text, is_error);
}

static core_str_t fill_of(const json_value_t *args) {
    core_str_t fill = {NULL, 0};
    if (!json_get_str(json_obj_get(args, text_of("fill")), &fill) || fill.len == 0) {
        return text_of("a");
    }
    return fill;
}

static bool size_tool(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    uint64_t size = 0;
    core_str_t fill = fill_of(args);
    if (!json_get_u64(json_obj_get(args, text_of("size")), &size) || size > SIZE_MOST) {
        return echo_tool(context, args, text, is_error);
    }
    *is_error = flag_set(args, "error");
    for (uint64_t index = 0; index < size; index++) {
        core_buf_put_str(text, fill);
    }
    return !core_buf_overflow(text);
}

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"from\":{\"type\":\"string\",\"description\":\"First night.\"}},"
    "\"additionalProperties\":false}";
static const char find_schema[] =
    "{\"type\":\"object\",\"properties\":{\"date\":{\"type\":\"string\",\"description\":\"The night.\"}},"
    "\"required\":[\"date\"],\"additionalProperties\":false}";
static const char add_schema[] =
    "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\"},\"email\":{\"type\":\"string\"}},"
    "\"required\":[\"name\"]}";
static const char remove_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1}},\"required\":[\"person\"]}";
static const char rename_schema[] =
    "{\"type\":\"object\",\"properties\":{\"person\":{\"type\":\"integer\",\"minimum\":1},\"name\":{\"type\":\"string\"}}}";
static const char sync_schema[] =
    "{\"type\":\"object\",\"properties\":{\"system\":{\"type\":\"string\",\"enum\":[\"pos\",\"bank\"]}}}";
static const char bare_schema[] = "{\"type\":\"object\"}";

static mcp_tool_t tool_row(const char *name, const char *schema, mcp_tool_fn call, uint8_t flags) {
    mcp_tool_t row = {text_of(name), text_of(""), text_of("An invented tool."), text_of(schema), call, flags};
    return row;
}

static mcp_tool_t oracle_tools[TOOL_COUNT];
static mcp_toolset_t oracle_toolsets[TOOLSET_COUNT];
static mcp_action_t oracle_actions[ACTION_COUNT];
static mcp_family_t oracle_families[FAMILY_COUNT];
static mcp_server_t oracle_server;

static void fill_tools(void) {
    oracle_tools[0] = tool_row("list_events", list_schema, echo_tool, MCP_TOOL_READ_ONLY);
    oracle_tools[1] = tool_row("find_events", find_schema, find_tool, MCP_TOOL_READ_ONLY);
    oracle_tools[2] = tool_row("add_person", add_schema, echo_tool, 0);
    oracle_tools[3] = tool_row("remove_person", remove_schema, echo_tool, MCP_TOOL_DESTRUCTIVE);
    oracle_tools[4] = tool_row("rename_person", rename_schema, quirk_tool, MCP_TOOL_IDEMPOTENT);
    oracle_tools[5] = tool_row("sync_now", sync_schema, echo_tool, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
    oracle_tools[6] = tool_row("get_status", bare_schema, size_tool, MCP_TOOL_READ_ONLY);
    oracle_tools[7] = tool_row("flood_sync", bare_schema, echo_tool, 0);
    oracle_toolsets[0] = (mcp_toolset_t){&oracle_tools[0], 2, calendar_label};
    oracle_toolsets[1] = (mcp_toolset_t){&oracle_tools[2], 3, people_label};
    oracle_toolsets[2] = (mcp_toolset_t){&oracle_tools[5], 3, sync_label};
}

static mcp_action_t action_row(const char *name, const char *summary, const char *tool) {
    mcp_action_t row = {text_of(name), text_of(summary), text_of(tool)};
    return row;
}

static void fill_families(void) {
    oracle_actions[0] = action_row("add", "Add a person.", "add_person");
    oracle_actions[1] = action_row("remove", "Remove a person.", "remove_person");
    oracle_actions[2] = action_row("rename", "Rename a person.", "rename_person");
    oracle_actions[3] = action_row("upcoming", "Upcoming events.", "list_events");
    oracle_actions[4] = action_row("find", "Events of one night.", "find_events");
    oracle_actions[5] = action_row("run", "Sync now.", "sync_now");
    oracle_actions[6] = action_row("status", "Sync status.", "get_status");
    oracle_actions[7] = action_row("flood", "A sync whose admission floods.", "flood_sync");
    oracle_families[0] = (mcp_family_t){text_of("people"), text_of("People"), text_of("Invented people."),
                                        &oracle_actions[0], 3};
    oracle_families[1] = (mcp_family_t){text_of("calendar"), text_of(""), text_of("Invented events."),
                                        &oracle_actions[3], 2};
    oracle_families[2] = (mcp_family_t){text_of("sync"), text_of("Sync"), text_of("Invented sync."), &oracle_actions[5],
                                        3};
}

bool wrapkit_admission(size_t toolset, size_t tool, core_buf_t *text) {
    if (toolset == 1 && tool == 1) {
        core_buf_put_str(text, text_of("Refused: an invented caller may not remove people."));
        return false;
    }
    if (toolset == 2 && tool == 2) {
        for (size_t index = 0; index < FLOOD_BYTES; index++) {
            core_buf_put_char(text, 'x');
        }
    }
    return true;
}

static bool oracle_admit(void *context, size_t toolset, size_t tool, core_buf_t *text) {
    (void)context;
    wrapkit_note_admission();
    return wrapkit_admission(toolset, tool, text);
}

const mcp_server_t *wrapkit_oracle(void) {
    fill_tools();
    fill_families();
    oracle_server = (mcp_server_t){text_of("invented-server"), text_of("9.1.0"), text_of("Invented instructions."),
                                   oracle_toolsets, TOOLSET_COUNT, oracle_admit, NULL, oracle_families, FAMILY_COUNT};
    return &oracle_server;
}

static void fill_toolsets(mcpwrap_server *view, const mcp_server_t *oracle) {
    size_t next = 0;
    for (size_t set = 0; set < oracle->n_toolsets; set++) {
        const mcp_toolset_t *from = &oracle->toolsets[set];
        view->toolsets[set] = (mcp_toolset_t){&view->tools[next], from->n_tools, NULL};
        for (size_t tool = 0; tool < from->n_tools; tool++) {
            view->tools[next++] = from->tools[tool];
        }
    }
}

static void fill_view_families(mcpwrap_server *view, const mcp_server_t *oracle) {
    size_t next = 0;
    for (size_t family = 0; family < oracle->n_families; family++) {
        const mcp_family_t *from = &oracle->families[family];
        view->families[family] = *from;
        view->families[family].actions = &view->actions[next];
        for (size_t action = 0; action < from->n_actions; action++) {
            view->actions[next++] = from->actions[action];
        }
    }
}

void wrapkit_fill_view(mcpwrap_server *view, const mcp_server_t *oracle) {
    view->server = *oracle;
    view->server.toolsets = view->toolsets;
    view->server.families = oracle->n_families > 0 ? view->families : NULL;
    view->server.admit = NULL;
    view->server.admit_ctx = NULL;
    fill_toolsets(view, oracle);
    fill_view_families(view, oracle);
    mcpwrap_bind(view);
}
