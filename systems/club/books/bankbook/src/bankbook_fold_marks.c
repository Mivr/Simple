#include "systems/club/books/bankbook/src/bankbook_internal.h"

static void count_refused(bankbook_slice_t *slice) {
    if (slice->n_refused < UINT32_MAX) slice->n_refused++;
}

static bool part_applied(const bankbook_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = bankbook_ref_state(ref);
    return textparts_complete(&state) || (part->part >= 1 && part->part < ref->next_part);
}

static void apply_part(bankbook_slice_t *slice, bankbook_text_ref_t *ref, const textparts_part_t *part) {
    textparts_state_t state = bankbook_ref_state(ref);
    if (ref->at > (uint32_t)BANKBOOK_POOL_BYTES - ref->declared) {
        count_refused(slice);
        return;
    }
    if (textparts_apply(&state, (char *)(slice->pool + ref->at), ref->declared, part) == TEXTPARTS_REFUSED) {
        count_refused(slice);
        return;
    }
    ref->received = (uint8_t)state.len;
    ref->next_part = state.next_part;
    ref->n_parts = state.n_parts;
}

void bankbook_fold_text(bankbook_slice_t *slice, const ev_t *event) {
    textparts_part_t part;
    bankbook_text_ref_t *ref;
    uint32_t line = 0;
    if (!ev_get(event, bankbook_row(BANKBOOK_TEXT_SET), &part, sizeof part)) return;
    if (!club_id_to_u32(part.owner, &line) || line > bankbook_lines_used(slice) ||
        part.field < BANKBOOK_TEXT_NAME || part.field > BANKBOOK_TEXT_PARTY_ACCOUNT) {
        count_refused(slice);
        return;
    }
    ref = &slice->lines[line - 1u].refs[part.field - 1u];
    if (part_applied(ref, &part)) return;
    apply_part(slice, ref, &part);
}

static void void_line(bankbook_line_t *line, uint8_t reason) {
    if (line->void_reason == 0) line->void_reason = reason;
}

static void void_statement(bankbook_slice_t *slice, uint16_t statement, uint8_t reason) {
    uint32_t used = bankbook_lines_used(slice), position;
    if (statement == 0 || statement > bankbook_statements_used(slice)) return;
    if (slice->statements[statement - 1u].void_reason == 0) slice->statements[statement - 1u].void_reason = reason;
    for (position = 0; position < used; position++) {
        if (slice->lines[position].line.statement == statement) void_line(&slice->lines[position].line, reason);
    }
}

void bankbook_fold_voided(bankbook_slice_t *slice, const ev_t *event) {
    bankbook_void_t decision;
    if (!ev_get(event, bankbook_row(BANKBOOK_VOIDED), &decision, sizeof decision)) return;
    if (decision.what == BANKBOOK_VOID_LINE && decision.id != 0 && decision.id <= bankbook_lines_used(slice)) {
        void_line(&slice->lines[decision.id - 1u].line, decision.reason);
    } else if (decision.what == BANKBOOK_VOID_STATEMENT && decision.id <= UINT16_MAX) {
        void_statement(slice, (uint16_t)decision.id, decision.reason);
    }
}
