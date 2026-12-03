#include <string.h>

#include "lib/mod/endpoints/src/endpoints_internal.h"

static void shift_run(endpoints_menu *menu, uint8_t row_kind, uint16_t slot, endpoints_cut cut) {
    endpoints_run run;
    endpoints_run_get(menu, row_kind, slot, &run);
    for (uint8_t index = 0; index < run.count; index++) {
        if (run.spans[index].bytes > 0 && run.spans[index].start >= cut.end) run.spans[index].start -= cut.bytes;
    }
    endpoints_run_put(menu, row_kind, slot, &run);
}

static void shift_spans(endpoints_menu *menu, endpoints_cut cut) {
    for (uint8_t row_kind = DECLARE_TOOL; row_kind <= DECLARE_SERVER; row_kind++) {
        uint16_t cap = endpoints_slot_cap(row_kind);
        for (uint16_t slot = 0; slot < cap; slot++) shift_run(menu, row_kind, slot, cut);
    }
}

void endpoints_texts_remove(endpoints_state *state, uint8_t row_kind, uint16_t slot) {
    endpoints_run run;
    endpoints_texts *texts = &state->texts;
    uint32_t start;
    uint32_t bytes;
    if (!endpoints_slot_accepted(state, row_kind, slot)) return;
    endpoints_run_get(&state->menu, row_kind, slot, &run);
    if (!endpoints_run_inside(&run, texts->used)) return;
    start = endpoints_run_start(&run);
    bytes = endpoints_run_bytes(&run);
    if (bytes == 0) return;
    memmove(texts->bytes + start, texts->bytes + start + bytes, texts->used - start - bytes);
    memset(texts->bytes + texts->used - bytes, 0, bytes);
    texts->used -= bytes;
    shift_spans(&state->menu, (endpoints_cut){.end = start + bytes, .bytes = bytes});
}

void endpoints_texts_append(endpoints_state *state, const endpoints_decision *decision) {
    endpoints_run run;
    endpoints_texts *texts = &state->texts;
    uint8_t row_kind = decision->row.row_kind;
    memset(&run, 0, sizeof run);
    run.count = endpoints_span_count(row_kind);
    for (uint8_t index = 0; index < run.count && !decision->retired; index++) {
        core_str_t text = decision->view.texts[index];
        if (text.len == 0 || texts->used > ENDPOINTS_TEXT_MAX || text.len > ENDPOINTS_TEXT_MAX - texts->used) continue;
        memcpy(texts->bytes + texts->used, text.ptr, text.len);
        run.spans[index] = (endpoints_text){.start = texts->used, .bytes = (uint32_t)text.len};
        texts->used += (uint32_t)text.len;
    }
    endpoints_run_put(&state->menu, row_kind, decision->slot, &run);
}

static void tool_set(endpoints_menu *menu, const endpoints_decision *decision) {
    endpoints_tool *tool = &menu->tools[decision->slot];
    memcpy(tool->hash, decision->row.hash, ENDPOINTS_HASH_BYTES);
    tool->address = decision->row.address;
    tool->row = decision->row.row;
    tool->annotations = decision->view.annotations;
    tool->accepted = 1;
    if (decision->fresh && menu->tool_count < ENDPOINTS_TOOLS_MAX) menu->tool_count++;
}

static void family_set(endpoints_menu *menu, const endpoints_decision *decision) {
    endpoints_family *family = &menu->families[decision->slot];
    memcpy(family->hash, decision->row.hash, ENDPOINTS_HASH_BYTES);
    family->row = decision->row.row;
    family->order = decision->view.order;
    family->accepted = 1;
    if (decision->fresh && menu->family_count < ENDPOINTS_FAMILIES_MAX) menu->family_count++;
}

static void action_set(endpoints_menu *menu, const endpoints_decision *decision) {
    endpoints_action *action = &menu->actions[decision->slot];
    memcpy(action->hash, decision->row.hash, ENDPOINTS_HASH_BYTES);
    action->row = decision->row.row;
    action->accepted = 1;
    if (decision->fresh && menu->action_count < ENDPOINTS_ACTIONS_MAX) menu->action_count++;
}

static void server_set(endpoints_menu *menu, const endpoints_decision *decision) {
    memcpy(menu->server.hash, decision->row.hash, ENDPOINTS_HASH_BYTES);
    menu->server.has_directory = decision->view.has_directory;
    menu->server.accepted = 1;
}

void endpoints_fields_set(endpoints_state *state, const endpoints_decision *decision) {
    if (decision->slot >= endpoints_slot_cap(decision->row.row_kind)) return;
    switch (decision->row.row_kind) {
    case DECLARE_TOOL: tool_set(&state->menu, decision); break;
    case DECLARE_FAMILY: family_set(&state->menu, decision); break;
    case DECLARE_ACTION: action_set(&state->menu, decision); break;
    case DECLARE_SERVER: server_set(&state->menu, decision); break;
    default: break;
    }
}
