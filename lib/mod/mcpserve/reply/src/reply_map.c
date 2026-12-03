#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/reply/src/reply_internal.h"

static bool same_text(const endpoints_state *table, endpoints_text span, core_str_t text) {
    core_str_t stored = {NULL, 0};
    if (text.len == 0u || !reply_text_of(table, span, &stored)) return false;
    return stored.ptr == text.ptr && stored.len == text.len;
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

bool reply_position_of(const reply_work *work, const mcpserve_pending *pending, uint16_t *family, uint16_t *action) {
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
