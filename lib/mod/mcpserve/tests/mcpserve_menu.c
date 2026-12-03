#include "lib/mod/mcpserve/tests/mcpserve_menu.h"

#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/fmt/jdom/jdom.h"

enum { ORACLE_ARENA = 1048576, ORACLE_TEXT = 32768, ORACLE_BODY = 262144, POST_BIT = 1 };

static const char server_name[] = "invented-front";
static const char server_version[] = "1.4.2";
static const char server_instructions[] = "Invented instructions for a test server.";
static const char add_schema[] = "{\"type\":\"object\",\"properties\":{\"amount\":{\"type\":\"integer\"}}}";
static const char show_schema[] = "{\"type\":\"object\",\"properties\":{\"tally\":{\"type\":\"string\"}}}";
static const char bare_schema[] = "{\"type\":\"object\"}";

static const menu_tool_row tool_rows[MENU_TOOLS] = {
    {"tally_add", "Add to a tally", "Adds an invented amount.", add_schema, {2, 1}, 0, 0, 0},
    {"tally_show", "", "Shows an invented tally.", show_schema, {2, 1}, 1, MCP_TOOL_READ_ONLY, 0},
    {"kiosk_ping", "Ping", "Pings an invented kiosk.", bare_schema, {1, 2}, 0, MCP_TOOL_IDEMPOTENT, 0},
    {"far_away", "Far", "A tool of a system no slot is bound to.", bare_schema, {5, 1}, 3, MCP_TOOL_DESTRUCTIVE, 0},
};

static const menu_action_row action_rows[MENU_ACTIONS] = {
    {"tally", "add", "tally_add"}, {"tally", "show", "tally_show"}, {"kiosk", "ping", "kiosk_ping"}, {"far", "go", "far_away"}};

static _Alignas(16) unsigned char oracle_arena[ORACLE_ARENA];
static char oracle_text[ORACLE_TEXT];
static char oracle_body[ORACLE_BODY];
static char oracle_args[MENU_ARGS_ROOM];
static core_buf_t oracle_args_buf;
static uint32_t oracle_tool_index;
static const menu_oracle_mode *oracle_mode;
static mcp_tool_t oracle_tools[MENU_TOOLS];
static mcp_toolset_t oracle_toolsets[3];
static mcp_action_t oracle_actions[MENU_ACTIONS];
static mcp_family_t oracle_families[MENU_FAMILIES];
static mcp_server_t oracle_server;

const menu_tool_row *menu_tool_of(uint16_t slot) {
    return slot < MENU_TOOLS ? &tool_rows[slot] : NULL;
}

void menu_reset(endpoints_state *table) {
    memset(table, 0, sizeof *table);
}

endpoints_text menu_put(endpoints_state *table, const char *text, uint32_t bytes) {
    endpoints_text span = {table->texts.used, bytes};
    if (bytes == 0u) return (endpoints_text){0, 0};
    memcpy(table->texts.bytes + table->texts.used, text, bytes);
    table->texts.used += bytes;
    return span;
}

static endpoints_text put_text(endpoints_state *table, const char *text) {
    return menu_put(table, text, (uint32_t)strlen(text));
}

void menu_server(endpoints_state *table, const char *service_email, uint8_t has_directory) {
    endpoints_server *server = &table->menu.server;
    server->name = put_text(table, server_name);
    server->version = put_text(table, server_version);
    server->instructions = put_text(table, server_instructions);
    server->service_email = put_text(table, service_email);
    server->service_name = put_text(table, "Invented reader");
    server->has_directory = has_directory;
    server->accepted = 1;
}

void menu_tool(endpoints_state *table, uint16_t slot, const menu_tool_row *row) {
    endpoints_tool *tool = &table->menu.tools[slot];
    tool->name = put_text(table, row->name);
    tool->title = put_text(table, row->title);
    tool->description = put_text(table, row->description);
    tool->schema = put_text(table, row->schema);
    tool->address = row->address;
    tool->row = row->row;
    tool->annotations = row->annotations;
    tool->accepted = 1;
    table->menu.tool_count++;
}

void menu_family(endpoints_state *table, uint16_t slot, uint16_t order, const char *name) {
    endpoints_family *family = &table->menu.families[slot];
    family->name = put_text(table, name);
    family->title = put_text(table, name);
    family->summary = put_text(table, "Invented family summary.");
    family->row = slot;
    family->order = order;
    family->accepted = 1;
    table->menu.family_count++;
}

void menu_action(endpoints_state *table, uint16_t slot, const menu_action_row *row) {
    endpoints_action *action = &table->menu.actions[slot];
    action->family = put_text(table, row->family);
    action->name = put_text(table, row->name);
    action->summary = put_text(table, "Invented action summary.");
    action->tool = put_text(table, row->tool);
    action->row = slot;
    action->accepted = 1;
    table->menu.action_count++;
}

void menu_endpoint(endpoints_state *table, uint16_t row, const char *path, uint8_t verbs) {
    endpoints_endpoint *endpoint = &table->rows.endpoints[row];
    memset(endpoint->path, 0, sizeof endpoint->path);
    memcpy(endpoint->path, path, strlen(path));
    endpoint->path_bytes = (uint8_t)strlen(path);
    endpoint->verbs = verbs;
    endpoint->serve = ENDPOINTS_SERVE_MCP;
    endpoint->accepted = 1;
    if (table->rows.endpoint_count < row + 1u) table->rows.endpoint_count = (uint8_t)(row + 1u);
}

void menu_default(endpoints_state *table) {
    menu_reset(table);
    menu_server(table, "reader@service.test", 1);
    for (uint16_t slot = 0; slot < MENU_TOOLS; slot++) menu_tool(table, slot, &tool_rows[slot]);
    menu_family(table, 0, 1, "tally");
    menu_family(table, 1, 0, "kiosk");
    menu_family(table, 2, 2, "far");
    for (uint16_t slot = 0; slot < MENU_ACTIONS; slot++) menu_action(table, slot, &action_rows[slot]);
    menu_endpoint(table, 0, "/mcp", POST_BIT);
}

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool oracle_call(void *context, const json_value_t *args, core_buf_t *text, bool *is_error) {
    uintptr_t index = (uintptr_t)context;
    (void)text;
    *is_error = false;
    oracle_tool_index = (uint32_t)index;
    core_buf_init(&oracle_args_buf, oracle_args, sizeof oracle_args);
    if (oracle_mode != NULL && oracle_mode->admit == MENU_ORACLE_FAIL) return false;
    return json_write(&oracle_args_buf, args);
}

static bool oracle_admit(void *context, size_t toolset, size_t tool, core_buf_t *text) {
    (void)context;
    (void)toolset;
    (void)tool;
    if (oracle_mode == NULL || oracle_mode->admit != 0u) return true;
    core_buf_put_str(text, text_of(oracle_mode->refusal));
    return false;
}

static mcp_tool_t oracle_tool(uint16_t slot) {
    const menu_tool_row *row = &tool_rows[slot];
    mcp_tool_t tool = {text_of(row->name), text_of(row->title), text_of(row->description), text_of(row->schema),
                       oracle_call, row->annotations};
    return tool;
}

static mcp_action_t oracle_action(const char *name, const char *tool) {
    mcp_action_t action = {text_of(name), text_of("Invented action summary."), text_of(tool)};
    return action;
}

static mcp_family_t oracle_family(const char *name, uint16_t first, size_t count) {
    mcp_family_t family = {text_of(name), text_of(name), text_of("Invented family summary."), &oracle_actions[first],
                           count};
    return family;
}

const mcp_server_t *menu_oracle(void) {
    oracle_tools[0] = oracle_tool(MENU_KIOSK_PING);
    oracle_tools[1] = oracle_tool(MENU_TALLY_ADD);
    oracle_tools[2] = oracle_tool(MENU_TALLY_SHOW);
    oracle_tools[3] = oracle_tool(MENU_FAR_AWAY);
    oracle_toolsets[0] = (mcp_toolset_t){&oracle_tools[0], 1, (void *)(uintptr_t)MENU_KIOSK_PING};
    oracle_toolsets[1] = (mcp_toolset_t){&oracle_tools[1], 2, (void *)(uintptr_t)MENU_TALLY_ADD};
    oracle_toolsets[2] = (mcp_toolset_t){&oracle_tools[3], 1, (void *)(uintptr_t)MENU_FAR_AWAY};
    oracle_actions[0] = oracle_action("ping", "kiosk_ping");
    oracle_actions[1] = oracle_action("add", "tally_add");
    oracle_actions[2] = oracle_action("show", "tally_show");
    oracle_actions[3] = oracle_action("go", "far_away");
    oracle_families[0] = oracle_family("kiosk", 0, 1);
    oracle_families[1] = oracle_family("tally", 1, 2);
    oracle_families[2] = oracle_family("far", 3, 1);
    oracle_server = (mcp_server_t){text_of(server_name), text_of(server_version), text_of(server_instructions),
                                   oracle_toolsets, 3, oracle_admit, NULL, oracle_families, MENU_FAMILIES};
    return &oracle_server;
}

static uint32_t oracle_write(mcp_out_t status, core_str_t body, char *answer, uint32_t room) {
    bool has_body = status.has_body;
    httpsrv_hdr_t header = {text_of("Content-Type"), text_of("application/json")};
    core_buf_t out;
    if (!core_buf_init(&out, answer, room)) return 0;
    if (!httpsrv_write_response(&out, status.status, &header, has_body ? 1u : 0u, has_body ? body : (core_str_t){NULL, 0},
                                false)) {
        return 0;
    }
    return (uint32_t)core_buf_len(&out);
}

uint32_t menu_oracle_answer(const mcp_in_t *request, const menu_oracle_mode *mode, char *answer, uint32_t room) {
    core_arena_t arena;
    core_buf_t text;
    core_buf_t body;
    mcp_out_t out = {0, false};
    oracle_mode = mode;
    oracle_tool_index = UINT32_MAX;
    core_buf_init(&oracle_args_buf, oracle_args, sizeof oracle_args);
    if (!core_arena_init(&arena, oracle_arena, sizeof oracle_arena) ||
        !core_buf_init(&text, oracle_text, sizeof oracle_text) || !core_buf_init(&body, oracle_body, sizeof oracle_body)) {
        return 0;
    }
    if (!mcp_handle(menu_oracle(), request, &arena, &text, &body, &out)) {
        return oracle_write((mcp_out_t){500, false}, (core_str_t){NULL, 0}, answer, room);
    }
    return oracle_write(out, core_buf_str(&body), answer, room);
}

core_str_t menu_oracle_args(void) {
    return core_buf_str(&oracle_args_buf);
}

uint32_t menu_oracle_tool(void) {
    return oracle_tool_index;
}
