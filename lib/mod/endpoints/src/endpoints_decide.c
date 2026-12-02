#include <string.h>

#include "lib/mod/endpoints/src/endpoints_internal.h"

static bool row_in_range(const declare_row *row) {
    if (row->address.system < 1 || row->address.system > CALL_SYSTEM_MAX) return false;
    if (row->address.slot < 1 || row->address.slot > CALL_SLOT_MAX) return false;
    return row->row_kind >= DECLARE_TOOL && row->row_kind <= DECLARE_ENDPOINT && row->row <= DECLARE_ROW_MAX;
}

static bool wire_matches_hash(const endpoints_input *input) {
    unsigned char hash[DECLARE_HASH_BYTES];
    declare_wire_hash(input->tail, input->row->wire_bytes, hash);
    return memcmp(hash, input->row->hash, DECLARE_HASH_BYTES) == 0;
}

static uint8_t wire_rule(const endpoints_input *input, endpoints_decision *decision) {
    if (!row_in_range(input->row)) {
        decision->ignored = 1;
        return ENDPOINTS_MALFORMED;
    }
    decision->answered = 1;
    if (input->row->wire_bytes > input->tail_bytes || (input->tail == NULL && input->row->wire_bytes > 0)) {
        decision->ignored = 1;
        return ENDPOINTS_MALFORMED;
    }
    return wire_matches_hash(input) ? 0 : ENDPOINTS_MALFORMED;
}

static bool front_only(uint8_t row_kind) {
    return row_kind != DECLARE_TOOL;
}

static bool is_own(const endpoints_state *state, const declare_row *row) {
    return row->address.system == state->own.system && row->address.slot == state->own.slot;
}

static bool names_valid(const endpoints_decision *decision) {
    const declare_view *declared = &decision->view;
    if (decision->row.row_kind == DECLARE_ENDPOINT) return endpoints_endpoint_valid(declared);
    if (decision->row.row_kind != DECLARE_ACTION || decision->retired) return true;
    return declared->texts[0].len > 0 && declared->texts[3].len > 0;
}

static uint8_t read_rule(const endpoints_input *input, endpoints_decision *decision) {
    uint8_t row_kind = input->row->row_kind;
    if (!declare_wire_read(input->tail, input->row->wire_bytes, row_kind, &decision->view)) return ENDPOINTS_MALFORMED;
    decision->retired = row_kind != DECLARE_ENDPOINT && decision->view.texts[endpoints_key_index(row_kind)].len == 0;
    return names_valid(decision) ? 0 : ENDPOINTS_MALFORMED;
}

static bool holds_this_row(const endpoints_state *state, const endpoints_decision *decision) {
    const uint8_t *hash = endpoints_slot_hash(state, decision->row.row_kind, decision->slot);
    if (hash == NULL || !endpoints_slot_accepted(state, decision->row.row_kind, decision->slot)) return false;
    return memcmp(hash, decision->row.hash, DECLARE_HASH_BYTES) == 0;
}

static uint8_t table_rule(const endpoints_state *state, endpoints_decision *decision) {
    decision->slot = endpoints_slot_find(state, &decision->row, &decision->fresh);
    if (holds_this_row(state, decision)) return ENDPOINTS_ACCEPTED;
    if (endpoints_name_taken(state, decision)) return ENDPOINTS_NAME_TAKEN;
    if (!endpoints_room(state, decision)) return ENDPOINTS_FULL;
    decision->changes = 1;
    return ENDPOINTS_ACCEPTED;
}

static uint8_t verdict_of(const endpoints_state *state, const endpoints_input *input, endpoints_decision *decision) {
    uint8_t verdict = wire_rule(input, decision);
    if (verdict != 0) return verdict;
    if (front_only(input->row->row_kind) && !is_own(state, input->row)) return ENDPOINTS_NOT_FRONT;
    if (input->row->row_kind == DECLARE_SERVER && input->row->row != 0) return ENDPOINTS_SECOND_SERVER;
    verdict = read_rule(input, decision);
    if (verdict != 0) return verdict;
    return table_rule(state, decision);
}

bool endpoints_decide(const endpoints_state *state, const endpoints_input *input, endpoints_decision *decision) {
    if (state == NULL || input == NULL || input->row == NULL || decision == NULL) return false;
    memset(decision, 0, sizeof *decision);
    decision->row = *input->row;
    decision->slot = ENDPOINTS_NO_SLOT;
    decision->verdict = verdict_of(state, input, decision);
    decision->generation = state->menu.generation;
    if (decision->changes && decision->generation < UINT32_MAX) decision->generation++;
    return true;
}
