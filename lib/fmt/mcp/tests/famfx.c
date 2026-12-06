#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcp/tests/famfx.h"

typedef struct famfx_ctx_t {
    const char *label;
    unsigned calls;
} famfx_ctx_t;

typedef struct famfx_admit_t {
    unsigned calls;
    size_t toolset;
    size_t tool;
} famfx_admit_t;


static famfx_ctx_t g_contexts[2] = {{"first", 0}, {"second", 0}};
static famfx_admit_t g_admitted;

static const char k_list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":512,"
    "\"default\":0,\"description\":\"Things to skip\"},\"kind\":{\"type\":\"string\",\"enum\":[\"a\",\"b\"],"
    "\"description\":\"Only this kind.\"}},\"additionalProperties\":false}";
static const char k_add_schema[] =
    "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"The new name.\"},"
    "\"kind\":{\"type\":\"string\",\"enum\":[\"b\",\"c\"],\"description\":\"Only this kind.\"},\"count\":{\"type\":"
    "\"integer\",\"minimum\":1,\"default\":1}},\"required\":[\"name\"],\"additionalProperties\":false}";
static const char k_drop_schema[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":256,"
    "\"description\":\"Changes to skip.\"},\"name\":{\"type\":\"string\",\"description\":\"The new name.\"}},"
    "\"required\":[\"name\"],\"additionalProperties\":false}";
static const char k_drop_offset_as_text[] =
    "{\"type\":\"object\",\"properties\":{\"offset\":{\"type\":\"string\"}},\"additionalProperties\":false}";
static const char k_drop_kind_with_items[] =
    "{\"type\":\"object\",\"properties\":{\"kind\":{\"type\":\"string\",\"enum\":[\"a\"],\"maxLength\":4}},"
    "\"additionalProperties\":false}";
static const char k_bare_schema[] = "{\"type\":\"object\"}";

static core_str_t text_of(const char *chars) { return core_str_from_cstr(chars); }

static bool echo_with_label(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    famfx_ctx_t *context = ctx;
    context->calls += 1;
    *is_error = false;
    core_buf_put_str(text, text_of(context->label));
    core_buf_put_char(text, ':');
    if (args == NULL) {
        core_buf_put_str(text, text_of("absent"));
        return !core_buf_overflow(text);
    }
    return json_write(text, args);
}

static mcp_tool_t tool_row(const char *name, const char *schema, uint8_t flags) {
    mcp_tool_t row = {text_of(name), text_of(""), text_of(""), text_of(schema), echo_with_label, flags};
    return row;
}

static mcp_tool_t g_first_tools[2];
static mcp_tool_t g_second_tools[3];
static mcp_toolset_t g_toolsets[2];
static mcp_action_t g_thing_actions[3];
static mcp_action_t g_ping_actions[1];
static mcp_action_t g_read_actions[2];
static mcp_family_t g_families[3];
static mcp_server_t g_server;

static mcp_action_t action_row(const char *name, const char *summary, const char *tool) {
    mcp_action_t row = {text_of(name), text_of(summary), text_of(tool)};
    return row;
}

static void fill_tools(const char *drop_schema) {
    g_first_tools[0] = tool_row("list_things", k_list_schema, MCP_TOOL_READ_ONLY);
    g_first_tools[1] = tool_row("add_thing", k_add_schema, 0);
    g_second_tools[0] = tool_row("drop_thing", drop_schema, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT);
    g_second_tools[1] = tool_row("ping_thing", k_bare_schema, MCP_TOOL_IDEMPOTENT);
    g_second_tools[2] = tool_row("read_more", k_bare_schema, MCP_TOOL_READ_ONLY);
    g_toolsets[0] = (mcp_toolset_t){g_first_tools, 2, &g_contexts[0]};
    g_toolsets[1] = (mcp_toolset_t){g_second_tools, 3, &g_contexts[1]};
}

static void fill_families(void) {
    g_thing_actions[0] = action_row("list", "Lists things.", "list_things");
    g_thing_actions[1] = action_row("add", "Adds a thing.", "add_thing");
    g_thing_actions[2] = action_row("drop", "Drops a thing.", "drop_thing");
    g_ping_actions[0] = action_row("ping", "Pings.", "ping_thing");
    g_read_actions[0] = action_row("more", "Reads more.", "read_more");
    g_families[0] = (mcp_family_t){text_of("things"), text_of("Things"), text_of("Example things."),
                                   g_thing_actions, 3};
    g_families[1] = (mcp_family_t){text_of("pings"), text_of(""), text_of("Example pings."), g_ping_actions, 1};
    g_families[2] = (mcp_family_t){text_of("reads"), text_of("Reads"), text_of("Example reads."), g_read_actions, 1};
}

static const char *drop_schema_of(famfx_variant_t variant) {
    if (variant == FAMFX_INCOMPATIBLE_TYPE) {
        return k_drop_offset_as_text;
    }
    return variant == FAMFX_INCOMPATIBLE_ITEMS ? k_drop_kind_with_items : k_drop_schema;
}

static void break_actions(famfx_variant_t variant) {
    switch (variant) {
    case FAMFX_EMPTY_ACTION_NAME: g_thing_actions[1].name = text_of(""); break;
    case FAMFX_EMPTY_ACTION_TOOL: g_thing_actions[1].tool = text_of(""); break;
    case FAMFX_NULL_SUMMARY: g_thing_actions[1].summary = (core_str_t){NULL, 3}; break;
    case FAMFX_TWIN_ACTIONS: g_thing_actions[1].name = text_of("list"); break;
    case FAMFX_UNKNOWN_TOOL: g_thing_actions[1].tool = text_of("no_such_tool"); break;
    case FAMFX_TOOL_IN_TWO_ACTIONS: g_read_actions[0].tool = text_of("ping_thing"); break;
    default: break;
    }
}

static void break_families(famfx_variant_t variant) {
    switch (variant) {
    case FAMFX_NULL_FAMILIES: g_server.families = NULL; break;
    case FAMFX_NO_ACTIONS: g_families[1].n_actions = 0; break;
    case FAMFX_NULL_ACTIONS: g_families[1].actions = NULL; break;
    case FAMFX_EMPTY_FAMILY_NAME: g_families[2].name = text_of(""); break;
    case FAMFX_TWIN_FAMILIES: g_families[2].name = text_of("pings"); break;
    case FAMFX_TOOL_IN_NO_ACTION: g_server.n_families = 2; break;
    default: break;
    }
}

const mcp_server_t *famfx_server(famfx_variant_t variant) {
    fill_tools(drop_schema_of(variant));
    fill_families();
    g_server = (mcp_server_t){text_of("family-server"), text_of("3.0.0"), text_of(""), g_toolsets, 2, NULL, NULL,
                              g_families, 3};
    break_actions(variant);
    break_families(variant);
    return &g_server;
}

static bool admit_and_record(void *ctx, size_t toolset, size_t tool, core_buf_t *text) {
    famfx_admit_t *admitted = ctx;
    (void)text;
    admitted->calls += 1;
    admitted->toolset = toolset;
    admitted->tool = tool;
    return true;
}

const mcp_server_t *famfx_admitting(void) {
    famfx_server(FAMFX_FINE);
    g_admitted = (famfx_admit_t){0, SIZE_MAX, SIZE_MAX};
    g_server.admit = admit_and_record;
    g_server.admit_ctx = &g_admitted;
    return &g_server;
}

unsigned famfx_tool_calls(size_t toolset) { return toolset < 2 ? g_contexts[toolset].calls : 0; }
unsigned famfx_admit_calls(void) { return g_admitted.calls; }
size_t famfx_admitted_toolset(void) { return g_admitted.toolset; }
size_t famfx_admitted_tool(void) { return g_admitted.tool; }
