#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/src/mcpserve_internal.h"

static bool same_text(const endpoints_state *table, endpoints_text span, core_str_t text) {
    core_str_t stored = {NULL, 0};
    if (text.len == 0u || !mcpserve_text_of(table, span, &stored)) return false;
    return stored.ptr == text.ptr && stored.len == text.len;
}

uint16_t mcpserve_tool_slot(const mcpserve_work *work) {
    const mcp_server_t *server = &work->scratch->server.server;
    core_str_t name = {NULL, 0};
    if (work->wrap.toolset >= server->n_toolsets || work->wrap.tool >= server->toolsets[work->wrap.toolset].n_tools) {
        return MCPSERVE_NO_SLOT;
    }
    name = server->toolsets[work->wrap.toolset].tools[work->wrap.tool].name;
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        const endpoints_tool *tool = &work->table->menu.tools[slot];
        if (tool->accepted == 1u && same_text(work->table, tool->name, name)) return slot;
    }
    return MCPSERVE_NO_SLOT;
}

uint16_t mcpserve_family_slot(const mcpserve_work *work) {
    const mcp_server_t *server = &work->scratch->server.server;
    if (work->wrap.family >= server->n_families) return MCPSERVE_NO_SLOT;
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) {
        const endpoints_family *family = &work->table->menu.families[slot];
        if (family->accepted == 1u && same_text(work->table, family->name, server->families[work->wrap.family].name)) {
            return slot;
        }
    }
    return MCPSERVE_NO_SLOT;
}

uint16_t mcpserve_action_slot(const mcpserve_work *work, uint16_t family_slot) {
    const mcp_server_t *server = &work->scratch->server.server;
    core_str_t name = {NULL, 0};
    if (family_slot == MCPSERVE_NO_SLOT || work->wrap.family >= server->n_families ||
        work->wrap.action >= server->families[work->wrap.family].n_actions) {
        return MCPSERVE_NO_SLOT;
    }
    name = server->families[work->wrap.family].actions[work->wrap.action].name;
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) {
        const endpoints_action *action = &work->table->menu.actions[slot];
        if (action->accepted == 1u && same_text(work->table, action->name, name)) return slot;
    }
    return MCPSERVE_NO_SLOT;
}

static bool action_place(const mcp_family_t *family, const endpoints_state *table, endpoints_text name,
                         uint16_t *action) {
    for (size_t place = 0; place < family->n_actions && place < MCPWRAP_ACTIONS; place++) {
        if (same_text(table, name, family->actions[place].name)) {
            *action = (uint16_t)place;
            return true;
        }
    }
    return false;
}

bool mcpserve_position_of(const mcpserve_work *work, const mcpserve_pending *pending, uint16_t *family, uint16_t *action) {
    const mcp_server_t *server = &work->scratch->server.server;
    const endpoints_menu *menu = &work->table->menu;
    if (pending->family >= ENDPOINTS_FAMILIES_MAX || pending->action >= ENDPOINTS_ACTIONS_MAX) return false;
    if (menu->families[pending->family].accepted != 1u || menu->actions[pending->action].accepted != 1u) return false;
    for (size_t place = 0; place < server->n_families && place < MCPWRAP_FAMILIES; place++) {
        if (same_text(work->table, menu->families[pending->family].name, server->families[place].name)) {
            *family = (uint16_t)place;
            return action_place(&server->families[place], work->table, menu->actions[pending->action].name, action);
        }
    }
    return false;
}
