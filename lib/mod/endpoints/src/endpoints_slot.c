#include <string.h>

#include "lib/mod/endpoints/src/endpoints_internal.h"

bool endpoints_slot_accepted(const endpoints_state *state, uint8_t row_kind, uint16_t slot) {
    if (slot >= endpoints_slot_cap(row_kind)) return false;
    switch (row_kind) {
    case DECLARE_TOOL: return state->menu.tools[slot].accepted != 0;
    case DECLARE_FAMILY: return state->menu.families[slot].accepted != 0;
    case DECLARE_ACTION: return state->menu.actions[slot].accepted != 0;
    case DECLARE_SERVER: return state->menu.server.accepted != 0;
    case DECLARE_ENDPOINT: return state->rows.endpoints[slot].accepted != 0;
    default: return false;
    }
}

const uint8_t *endpoints_slot_hash(const endpoints_state *state, uint8_t row_kind, uint16_t slot) {
    if (slot >= endpoints_slot_cap(row_kind)) return NULL;
    switch (row_kind) {
    case DECLARE_TOOL: return state->menu.tools[slot].hash;
    case DECLARE_FAMILY: return state->menu.families[slot].hash;
    case DECLARE_ACTION: return state->menu.actions[slot].hash;
    case DECLARE_SERVER: return state->menu.server.hash;
    case DECLARE_ENDPOINT: return state->endpoint_hash[slot];
    default: return NULL;
    }
}

static uint16_t tools_taken(const endpoints_state *state) {
    return state->menu.tool_count > ENDPOINTS_TOOLS_MAX ? ENDPOINTS_TOOLS_MAX : state->menu.tool_count;
}

static bool tool_is(const endpoints_tool *tool, const declare_row *row) {
    return tool->accepted != 0 && tool->address.system == row->address.system &&
           tool->address.slot == row->address.slot && tool->row == row->row;
}

static uint16_t tool_slot_find(const endpoints_state *state, const declare_row *row, uint8_t *fresh) {
    uint16_t taken = tools_taken(state);
    for (uint16_t slot = 0; slot < taken; slot++) {
        if (tool_is(&state->menu.tools[slot], row)) return slot;
    }
    *fresh = 1;
    return taken < ENDPOINTS_TOOLS_MAX ? taken : ENDPOINTS_NO_SLOT;
}

uint16_t endpoints_slot_find(const endpoints_state *state, const declare_row *row, uint8_t *fresh) {
    uint16_t slot = row->row_kind == DECLARE_SERVER ? 0 : row->row;
    *fresh = 0;
    if (row->row_kind == DECLARE_TOOL) return tool_slot_find(state, row, fresh);
    if (slot >= endpoints_slot_cap(row->row_kind)) return ENDPOINTS_NO_SLOT;
    *fresh = endpoints_slot_accepted(state, row->row_kind, slot) ? 0 : 1;
    return slot;
}

static core_str_t held_text(const endpoints_state *state, uint8_t row_kind, uint16_t slot, uint8_t index) {
    endpoints_run run;
    endpoints_run_get(&state->menu, row_kind, slot, &run);
    return endpoints_text_of(&state->texts, run.spans[index]);
}

static bool held_by_other(const endpoints_state *state, const endpoints_decision *decision, uint8_t index,
                          uint8_t scope) {
    uint8_t row_kind = decision->row.row_kind;
    uint16_t count = row_kind == DECLARE_TOOL ? tools_taken(state) : endpoints_slot_cap(row_kind);
    core_str_t key = decision->view.texts[index];
    for (uint16_t slot = 0; slot < count; slot++) {
        if (slot == decision->slot || !endpoints_slot_accepted(state, row_kind, slot)) continue;
        if (!core_str_eq(held_text(state, row_kind, slot, index), key)) continue;
        if (core_str_eq(held_text(state, row_kind, slot, scope), decision->view.texts[scope])) return true;
    }
    return false;
}

static bool path_held_by_other(const endpoints_state *state, const endpoints_decision *decision) {
    core_str_t path = decision->view.texts[0];
    for (uint16_t slot = 0; slot < ENDPOINTS_ROWS_MAX; slot++) {
        const endpoints_endpoint *endpoint = &state->rows.endpoints[slot];
        if (slot == decision->slot || endpoint->accepted == 0 || endpoint->path_bytes > ENDPOINTS_PATH_MAX) continue;
        if (core_str_eq((core_str_t){endpoint->path, endpoint->path_bytes}, path)) return true;
    }
    return false;
}

bool endpoints_name_taken(const endpoints_state *state, const endpoints_decision *decision) {
    switch (decision->row.row_kind) {
    case DECLARE_TOOL: return !decision->retired && held_by_other(state, decision, 0, 0);
    case DECLARE_FAMILY: return !decision->retired && held_by_other(state, decision, 0, 0);
    case DECLARE_ACTION:
        return !decision->retired && (held_by_other(state, decision, 1, 0) || held_by_other(state, decision, 3, 3));
    case DECLARE_ENDPOINT: return path_held_by_other(state, decision);
    default: return false;
    }
}
