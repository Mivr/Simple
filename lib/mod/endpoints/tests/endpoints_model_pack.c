#include <string.h>

#include "lib/mod/endpoints/tests/endpoints_model.h"

typedef struct pack_spans {
    endpoints_text spans[MODEL_TEXTS];
} pack_spans;

static pack_spans pack_places[5][ENDPOINTS_ACTIONS_MAX];

static void pack_run(endpoints_state *state, uint8_t row_kind, uint16_t slot) {
    const model_row *row = model_slot(row_kind, slot);
    pack_spans *places = &pack_places[row_kind - 1][slot];
    for (int index = 0; index < MODEL_TEXTS; index++) {
        core_str_t text = model_text_of(row->texts[index]);
        if (text.len == 0) continue;
        memcpy(state->texts.bytes + state->texts.used, text.ptr, text.len);
        places->spans[index] = (endpoints_text){state->texts.used, (uint32_t)text.len};
        state->texts.used += (uint32_t)text.len;
    }
}

static bool next_run(uint64_t after, uint8_t *row_kind, uint16_t *slot) {
    uint64_t best = UINT64_MAX;
    for (uint8_t kind = DECLARE_TOOL; kind <= DECLARE_SERVER; kind++) {
        for (uint16_t index = 0; index < model_cap(kind); index++) {
            const model_row *row = model_slot(kind, index);
            if (!row->accepted || endpoints_model_run(row) == 0 || row->stamp <= after || row->stamp >= best) continue;
            best = row->stamp;
            *row_kind = kind;
            *slot = index;
        }
    }
    return best != UINT64_MAX;
}

static void pack_texts(endpoints_state *state) {
    uint64_t after = 0;
    uint8_t row_kind = 0;
    uint16_t slot = 0;
    for (size_t kind = 0; kind < sizeof pack_places / sizeof pack_places[0]; kind++) memset(pack_places[kind], 0, sizeof pack_places[kind]);
    while (next_run(after, &row_kind, &slot)) {
        pack_run(state, row_kind, slot);
        after = model_slot(row_kind, slot)->stamp;
    }
}

static void pack_endpoints(endpoints_state *state) {
    for (uint8_t slot = 0; slot < ENDPOINTS_ROWS_MAX; slot++) {
        const model_row *row = &model_table.endpoints[slot];
        endpoints_endpoint *endpoint = &state->rows.endpoints[slot];
        core_str_t path = model_text_of(row->texts[0]);
        if (!row->accepted) continue;
        memcpy(endpoint->path, path.ptr, path.len);
        endpoint->path_bytes = (uint8_t)path.len;
        endpoint->verbs = row->verbs;
        endpoint->serve = row->serve;
        endpoint->accepted = 1;
        memcpy(state->endpoint_hash[slot], row->hash, DECLARE_HASH_BYTES);
        state->rows.endpoint_count = (uint8_t)(slot + 1);
    }
}

static void pack_tool(endpoints_menu *menu, uint16_t slot) {
    const model_row *row = &model_table.tools[slot];
    const pack_spans *places = &pack_places[DECLARE_TOOL - 1][slot];
    endpoints_tool *tool = &menu->tools[slot];
    if (!row->accepted) return;
    tool->name = places->spans[0];
    tool->title = places->spans[1];
    tool->description = places->spans[2];
    tool->schema = places->spans[3];
    memcpy(tool->hash, row->hash, DECLARE_HASH_BYTES);
    tool->address = row->address;
    tool->row = row->row;
    tool->annotations = row->annotations;
    tool->accepted = 1;
}

static void pack_family(endpoints_menu *menu, uint16_t slot) {
    const model_row *row = &model_table.families[slot];
    const pack_spans *places = &pack_places[DECLARE_FAMILY - 1][slot];
    endpoints_family *family = &menu->families[slot];
    if (!row->accepted) return;
    family->name = places->spans[0];
    family->title = places->spans[1];
    family->summary = places->spans[2];
    memcpy(family->hash, row->hash, DECLARE_HASH_BYTES);
    family->row = row->row;
    family->order = row->order;
    family->accepted = 1;
    menu->family_count++;
}

static void pack_action(endpoints_menu *menu, uint16_t slot) {
    const model_row *row = &model_table.actions[slot];
    const pack_spans *places = &pack_places[DECLARE_ACTION - 1][slot];
    endpoints_action *action = &menu->actions[slot];
    if (!row->accepted) return;
    action->family = places->spans[0];
    action->name = places->spans[1];
    action->summary = places->spans[2];
    action->tool = places->spans[3];
    memcpy(action->hash, row->hash, DECLARE_HASH_BYTES);
    action->row = row->row;
    action->accepted = 1;
    menu->action_count++;
}

static void pack_server(endpoints_menu *menu) {
    const model_row *row = &model_table.server;
    const pack_spans *places = &pack_places[DECLARE_SERVER - 1][0];
    if (!row->accepted) return;
    menu->server.name = places->spans[0];
    menu->server.version = places->spans[1];
    menu->server.instructions = places->spans[2];
    menu->server.service_email = places->spans[3];
    menu->server.service_name = places->spans[4];
    memcpy(menu->server.hash, row->hash, DECLARE_HASH_BYTES);
    menu->server.has_directory = row->has_directory;
    menu->server.accepted = 1;
}

static uint32_t pack_list(void) {
    uint32_t total = 0;
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_ACTION; row_kind++) {
        for (uint16_t slot = 0; slot < model_cap(row_kind); slot++) {
            const model_row *row = model_slot(row_kind, slot);
            if (row->accepted) total += model_list_share(row_kind, row);
        }
    }
    return total;
}

void model_render(endpoints_state *state) {
    endpoints_menu *menu = &state->menu;
    memset(state, 0, sizeof *state);
    state->own = model_table.own;
    pack_endpoints(state);
    pack_texts(state);
    for (uint16_t slot = 0; slot < ENDPOINTS_TOOLS_MAX; slot++) pack_tool(menu, slot);
    for (uint16_t slot = 0; slot < ENDPOINTS_FAMILIES_MAX; slot++) pack_family(menu, slot);
    for (uint16_t slot = 0; slot < ENDPOINTS_ACTIONS_MAX; slot++) pack_action(menu, slot);
    pack_server(menu);
    menu->generation = model_table.generation;
    menu->list_bytes = pack_list();
    menu->tool_count = model_table.tool_count;
    menu->ignored = model_table.ignored;
}

static endpoints_state model_rendered;

bool model_matches(const endpoints_state *state) {
    model_render(&model_rendered);
    return state != NULL && memcmp(&model_rendered, state, sizeof model_rendered) == 0;
}
