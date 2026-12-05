#include "lib/mod/endpoints/catalog/endpoints_complete.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static bool blank(const char *text) {
    return text == NULL || text[0] == '\0';
}

static uint16_t counted(const void *rows, uint16_t count) {
    return rows == NULL ? 0 : count;
}

static bool same_chars(const char *held, uint32_t bytes, const char *wanted) {
    const char *text = wanted == NULL ? "" : wanted;
    for (uint32_t place = 0; place < bytes; place++) {
        if (text[place] == '\0' || text[place] != held[place]) return false;
    }
    return text[bytes] == '\0';
}

static bool text_is(const endpoints_state *state, endpoints_text span, const char *wanted) {
    uint32_t used = state->texts.used;
    if (span.bytes == 0u) return blank(wanted);
    if (used > ENDPOINTS_TEXT_MAX || span.start > used || span.bytes > used - span.start) return false;
    return same_chars(state->texts.bytes + span.start, span.bytes, wanted);
}

static bool same_address(call_address left, call_address right) {
    return left.system == right.system && left.slot == right.slot;
}

static bool endpoint_held(const endpoints_state *state, const declare_endpoint *row, uint16_t index) {
    const endpoints_endpoint *held = NULL;
    if (index >= ENDPOINTS_ROWS_MAX || index >= state->rows.endpoint_count) return false;
    held = &state->rows.endpoints[index];
    if (held->accepted != 1u || held->verbs != row->verbs || held->serve != row->serve) return false;
    if (held->path_bytes == 0u || held->path_bytes > ENDPOINTS_PATH_MAX) return false;
    return same_chars(held->path, held->path_bytes, row->path);
}

static bool server_held(const endpoints_state *state, const declare_server *row) {
    const endpoints_server *held = &state->menu.server;
    if (held->accepted != 1u) return false;
    if (blank(row->name)) return held->name.bytes == 0u;
    if (held->has_directory != row->has_directory || !text_is(state, held->name, row->name)) return false;
    if (!text_is(state, held->version, row->version) || !text_is(state, held->instructions, row->instructions)) return false;
    return text_is(state, held->service_email, row->service_email) && text_is(state, held->service_name, row->service_name);
}

static bool tool_same(const endpoints_state *state, const endpoints_tool *held, const declare_tool *row) {
    if (blank(row->name)) return held->name.bytes == 0u;
    if (held->annotations != row->annotations || !text_is(state, held->name, row->name)) return false;
    if (!text_is(state, held->title, row->title) || !text_is(state, held->description, row->description)) return false;
    return text_is(state, held->schema, row->schema);
}

static bool tool_held(const endpoints_state *state, const declare_tool *row, uint16_t index) {
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        const endpoints_tool *held = &state->menu.tools[slot];
        if (held->accepted == 1u && held->row == index && same_address(held->address, state->own)) {
            return tool_same(state, held, row);
        }
    }
    return false;
}

static bool family_held(const endpoints_state *state, const declare_family *row, uint16_t index) {
    const endpoints_family *held = NULL;
    if (index >= ENDPOINTS_FAMILIES_MAX) return false;
    held = &state->menu.families[index];
    if (held->accepted != 1u) return false;
    if (blank(row->name)) return held->name.bytes == 0u;
    if (held->order != row->order || !text_is(state, held->name, row->name)) return false;
    return text_is(state, held->title, row->title) && text_is(state, held->summary, row->summary);
}

static bool action_held(const endpoints_state *state, const declare_action *row, uint16_t index) {
    const endpoints_action *held = NULL;
    if (index >= ENDPOINTS_ACTIONS_MAX) return false;
    held = &state->menu.actions[index];
    if (held->accepted != 1u) return false;
    if (blank(row->name)) return held->name.bytes == 0u;
    if (!text_is(state, held->family, row->family) || !text_is(state, held->name, row->name)) return false;
    return text_is(state, held->summary, row->summary) && text_is(state, held->tool, row->tool);
}

static bool tool_served(const endpoints_tool *held) {
    if (held->accepted != 1u || held->name.bytes == 0u || held->row > DECLARE_ROW_MAX) return false;
    return held->address.system >= 1u && held->address.system <= CALL_SYSTEM_MAX && held->address.slot >= 1u &&
           held->address.slot <= CALL_SLOT_MAX;
}

static bool tool_named(const endpoints_state *state, const char *name) {
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) {
        const endpoints_tool *held = &state->menu.tools[slot];
        if (tool_served(held) && text_is(state, held->name, name)) return true;
    }
    return false;
}

static bool every_endpoint(const endpoints_state *state, const declare_table *table) {
    uint16_t count = counted(table->endpoints, table->endpoint_count);
    for (uint16_t index = 0; index < count; index++) {
        if (!endpoint_held(state, &table->endpoints[index], index)) return false;
    }
    return true;
}

static bool the_server(const endpoints_state *state, const declare_table *table) {
    return table->server == NULL || server_held(state, table->server);
}

static bool every_tool(const endpoints_state *state, const declare_table *table) {
    uint16_t count = counted(table->tools, table->tool_count);
    for (uint16_t index = 0; index < count; index++) {
        if (!tool_held(state, &table->tools[index], index)) return false;
    }
    return true;
}

static bool every_family(const endpoints_state *state, const declare_table *table) {
    uint16_t count = counted(table->families, table->family_count);
    for (uint16_t index = 0; index < count; index++) {
        if (!family_held(state, &table->families[index], index)) return false;
    }
    return true;
}

static bool every_action(const endpoints_state *state, const declare_table *table) {
    uint16_t count = counted(table->actions, table->action_count);
    for (uint16_t index = 0; index < count; index++) {
        if (!action_held(state, &table->actions[index], index)) return false;
    }
    return true;
}

static bool every_action_tool(const endpoints_state *state, const declare_table *table) {
    uint16_t count = counted(table->actions, table->action_count);
    for (uint16_t index = 0; index < count; index++) {
        const declare_action *row = &table->actions[index];
        if (blank(row->name) || blank(row->tool)) continue;
        if (!tool_named(state, row->tool)) return false;
    }
    return true;
}

bool endpoints_complete(const endpoints_state *state, const declare_table *table) {
    if (state == NULL || table == NULL) return false;
    if (!every_endpoint(state, table) || !the_server(state, table) || !every_tool(state, table)) return false;
    return every_family(state, table) && every_action(state, table) && every_action_tool(state, table);
}
