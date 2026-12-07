#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/mcpserve/src/mcpserve_internal.h"

enum { TOOL_KEY_SLOTS = 8, TOOL_KEY_ROWS = 256, FAMILY_KEY_SLOTS = 32, BITS = 8, TOOL_BYTES = ENDPOINTS_TOOLS_MAX / BITS };

typedef struct view_build {
    const endpoints_state *table;
    mcpwrap_server *server;
    uint16_t tools;
    uint16_t actions;
    bool sound;
    uint8_t reserved[3];
    call_address address;
    uint8_t family_of[ENDPOINTS_ACTIONS_MAX];
    uint8_t named_once[TOOL_BYTES];
    uint8_t named_twice[TOOL_BYTES];
} view_build;

bool mcpserve_text_of(const endpoints_state *table, endpoints_text span, core_str_t *text) {
    uint64_t end = (uint64_t)span.start + span.bytes;
    if (table->texts.used > ENDPOINTS_TEXT_MAX || end > table->texts.used) return false;
    *text = (core_str_t){table->texts.bytes + span.start, span.bytes};
    return true;
}

static core_str_t text_at(view_build *build, endpoints_text span) {
    core_str_t text = {build->table->texts.bytes, 0};
    if (!mcpserve_text_of(build->table, span, &text)) build->sound = false;
    return text;
}

static bool texts_equal(view_build *build, endpoints_text left, endpoints_text right) {
    return core_str_eq(text_at(build, left), text_at(build, right));
}

static bool bit_of(const uint8_t *bits, uint16_t index) {
    return (bits[index / BITS] & (1u << (index % BITS))) != 0u;
}

static void set_bit(uint8_t *bits, uint16_t index) {
    bits[index / BITS] = (uint8_t)(bits[index / BITS] | (1u << (index % BITS)));
}

static bool named_once(const view_build *build, uint16_t tool) {
    return bit_of(build->named_once, tool) && !bit_of(build->named_twice, tool);
}

static bool family_candidate(const endpoints_family *family) {
    return family->accepted == 1u && family->name.bytes > 0u;
}

static bool tool_candidate(const endpoints_tool *tool) {
    if (tool->accepted != 1u || tool->name.bytes == 0u || tool->row > DECLARE_ROW_MAX) return false;
    return tool->address.system >= 1u && tool->address.system <= CALL_SYSTEM_MAX && tool->address.slot >= 1u &&
           tool->address.slot <= CALL_SLOT_MAX;
}

static uint16_t family_named(view_build *build, endpoints_text name) {
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
        const endpoints_family *family = &build->table->menu.families[slot];
        if (family_candidate(family) && texts_equal(build, family->name, name)) return slot;
    }
    return MCPSERVE_NO_SLOT;
}

static uint16_t tool_named(view_build *build, endpoints_text name) {
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        const endpoints_tool *tool = &build->table->menu.tools[slot];
        if (tool_candidate(tool) && texts_equal(build, tool->name, name)) return slot;
    }
    return MCPSERVE_NO_SLOT;
}

static void mark_action(view_build *build, uint16_t slot) {
    const endpoints_action *action = &build->table->menu.actions[slot];
    uint16_t family = MCPSERVE_NO_SLOT;
    uint16_t tool = MCPSERVE_NO_SLOT;
    if (action->accepted != 1u || action->name.bytes == 0u) return;
    family = family_named(build, action->family);
    tool = tool_named(build, action->tool);
    if (family == MCPSERVE_NO_SLOT || tool == MCPSERVE_NO_SLOT) return;
    build->family_of[slot] = (uint8_t)(family + 1u);
    if (bit_of(build->named_once, tool)) set_bit(build->named_twice, tool);
    set_bit(build->named_once, tool);
}

static void prune_action(view_build *build, uint16_t slot) {
    uint16_t tool = MCPSERVE_NO_SLOT;
    if (build->family_of[slot] == 0u) return;
    tool = tool_named(build, build->table->menu.actions[slot].tool);
    if (tool == MCPSERVE_NO_SLOT || !named_once(build, tool)) build->family_of[slot] = 0;
}

static bool tool_served(const view_build *build, uint16_t slot) {
    return tool_candidate(&build->table->menu.tools[slot]) && named_once(build, slot);
}

static bool family_served(const view_build *build, uint16_t slot) {
    for (uint16_t action = 0; action < ENDPOINTS_ACTIONS_MAX; action++) {
        if (build->family_of[action] == slot + 1u) return true;
    }
    return false;
}

static uint32_t tool_key(const endpoints_tool *tool) {
    return ((uint32_t)tool->address.system * TOOL_KEY_SLOTS + tool->address.slot) * TOOL_KEY_ROWS + tool->row;
}

static uint16_t next_tool(const view_build *build, uint32_t after, bool first) {
    uint16_t best = MCPSERVE_NO_SLOT;
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        uint32_t key = tool_key(&build->table->menu.tools[slot]);
        if (!tool_served(build, slot) || (!first && key <= after)) continue;
        if (best == MCPSERVE_NO_SLOT || key < tool_key(&build->table->menu.tools[best])) best = slot;
    }
    return best;
}

static bool same_address(call_address left, call_address right) {
    return left.system == right.system && left.slot == right.slot;
}

static void place_tool(view_build *build, uint16_t slot) {
    const endpoints_tool *row = &build->table->menu.tools[slot];
    mcp_server_t *server = &build->server->server;
    mcp_tool_t *tool = &build->server->tools[build->tools];
    if (server->n_toolsets == 0u || !same_address(build->address, row->address)) {
        build->server->toolsets[server->n_toolsets] = (mcp_toolset_t){tool, 0, NULL};
        server->n_toolsets++;
    }
    *tool = (mcp_tool_t){text_at(build, row->name), text_at(build, row->title), text_at(build, row->description),
                         text_at(build, row->schema), NULL, row->annotations};
    build->server->toolsets[server->n_toolsets - 1u].n_tools++;
    build->address = row->address;
    build->tools++;
}

static void fill_tools(view_build *build) {
    uint32_t last = 0;
    bool first = true;
    uint16_t slot = next_tool(build, last, first);
    while (slot != MCPSERVE_NO_SLOT && build->tools < MCPWRAP_TOOLS) {
        place_tool(build, slot);
        last = tool_key(&build->table->menu.tools[slot]);
        first = false;
        slot = next_tool(build, last, first);
    }
}

static uint32_t family_key(const view_build *build, uint16_t slot) {
    return (uint32_t)build->table->menu.families[slot].order * FAMILY_KEY_SLOTS + slot;
}

static uint16_t next_family(view_build *build, uint32_t after, bool first) {
    uint16_t best = MCPSERVE_NO_SLOT;
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
        uint32_t key = family_key(build, slot);
        if (!family_served(build, slot) || (!first && key <= after)) continue;
        if (best == MCPSERVE_NO_SLOT || key < family_key(build, best)) best = slot;
    }
    return best;
}

static void place_action(view_build *build, mcp_family_t *family, uint16_t slot) {
    const endpoints_action *row = &build->table->menu.actions[slot];
    build->server->actions[build->actions] =
        (mcp_action_t){text_at(build, row->name), text_at(build, row->summary), text_at(build, row->tool)};
    build->actions++;
    family->n_actions++;
}

static void place_family(view_build *build, uint16_t slot) {
    const endpoints_family *row = &build->table->menu.families[slot];
    mcp_family_t *family = &build->server->families[build->server->server.n_families];
    *family = (mcp_family_t){text_at(build, row->name), text_at(build, row->title), text_at(build, row->summary),
                             &build->server->actions[build->actions], 0};
    for (uint16_t action = 0; action < ENDPOINTS_ACTIONS_MAX; action++) {
        if (build->family_of[action] == slot + 1u) place_action(build, family, action);
    }
    build->server->server.n_families++;
}

static void fill_families(view_build *build) {
    uint32_t last = 0;
    bool first = true;
    uint16_t slot = next_family(build, last, first);
    while (slot != MCPSERVE_NO_SLOT) {
        place_family(build, slot);
        last = family_key(build, slot);
        first = false;
        slot = next_family(build, last, first);
    }
}

static bool counts_hold(const endpoints_menu *menu) {
    return menu->tool_count <= ENDPOINTS_TOOLS_MAX && menu->family_count <= ENDPOINTS_FAMILIES_MAX &&
           menu->action_count <= ENDPOINTS_ACTIONS_MAX;
}

static void check_tool(view_build *build, const endpoints_tool *tool) {
    (void)text_at(build, tool->name);
    (void)text_at(build, tool->title);
    (void)text_at(build, tool->description);
    (void)text_at(build, tool->schema);
}

static void check_family(view_build *build, const endpoints_family *family) {
    (void)text_at(build, family->name);
    (void)text_at(build, family->title);
    (void)text_at(build, family->summary);
}

static void check_action(view_build *build, const endpoints_action *action) {
    (void)text_at(build, action->family);
    (void)text_at(build, action->name);
    (void)text_at(build, action->summary);
    (void)text_at(build, action->tool);
}

static void check_spans(view_build *build) {
    const endpoints_menu *menu = &build->table->menu;
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        if (menu->tools[slot].accepted == 1u) check_tool(build, &menu->tools[slot]);
    }
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
        if (menu->families[slot].accepted == 1u) check_family(build, &menu->families[slot]);
    }
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) {
        if (menu->actions[slot].accepted == 1u) check_action(build, &menu->actions[slot]);
    }
}

static void fill_server(view_build *build) {
    const endpoints_server *row = &build->table->menu.server;
    mcp_server_t *server = &build->server->server;
    server->name = text_at(build, row->name);
    server->version = text_at(build, row->version);
    server->instructions = text_at(build, row->instructions);
    server->toolsets = build->server->toolsets;
    server->families = build->server->families;
}

bool mcpserve_view_build(mcpwrap_server *server, const endpoints_state *table) {
    view_build build;
    memset(&build, 0, sizeof build);
    memset(&server->server, 0, sizeof server->server);
    build.table = table;
    build.server = server;
    build.sound = counts_hold(&table->menu);
    check_spans(&build);
    fill_server(&build);
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) mark_action(&build, slot);
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) prune_action(&build, slot);
    fill_tools(&build);
    fill_families(&build);
    if (!build.sound) memset(&server->server, 0, sizeof server->server);
    return build.sound;
}
