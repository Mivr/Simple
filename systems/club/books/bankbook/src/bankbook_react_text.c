#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

static bool same_part_of_stored(const bankbook_slice_t *slice, const bankbook_text_ref_t *ref,
                                const textparts_part_t *part) {
    textparts_part_t made;
    core_str_t stored = {(const char *)(slice->pool + ref->at), ref->received};
    if (!textparts_make(stored, part->part, &made)) return false;
    memcpy(made.owner, part->owner, sizeof made.owner);
    made.field = part->field;
    return memcmp(&made, part, sizeof made) == 0;
}

static bool applies_whole(const bankbook_text_ref_t *ref, const textparts_part_t *part) {
    char scratch[BANKBOOK_NAME_MAX];
    textparts_state_t state = bankbook_ref_state(ref);
    if (textparts_apply(&state, scratch, ref->declared, part) == TEXTPARTS_REFUSED) return false;
    return (unsigned)part->part + 1u < (unsigned)part->n_parts || state.len == ref->declared;
}

static uint8_t text_problem(const bankbook_slice_t *slice, const textparts_part_t *part, uint32_t line) {
    const bankbook_line_rec_t *record;
    const bankbook_text_ref_t *ref;
    if (line == 0 || !bankbook_part_fields_ok(part)) return BANKBOOK_REJECT_BAD_FIELD;
    record = bankbook_line_rec(slice, line);
    if (record == NULL) return BANKBOOK_REJECT_UNKNOWN;
    ref = &record->refs[part->field - 1u];
    if (ref->declared == 0) return BANKBOOK_REJECT_TEXT_ORDER;
    if (bankbook_ref_complete(ref)) {
        return same_part_of_stored(slice, ref, part) ? BANKBOOK_NOTHING : BANKBOOK_REJECT_TEXT_DONE;
    }
    return applies_whole(ref, part) ? BANKBOOK_VALID : BANKBOOK_REJECT_TEXT_ORDER;
}

void bankbook_react_text(const bankbook_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    textparts_part_t part;
    bankbook_rejected_t rejected;
    uint32_t line = 0;
    uint8_t problem;
    if (!ev_get(command, bankbook_row(BANKBOOK_PUT_TEXT), &part, sizeof part)) return;
    if (!club_id_to_u32(part.owner, &line)) line = 0;
    problem = text_problem(slice, &part, line);
    if (problem == BANKBOOK_NOTHING) return;
    if (problem == BANKBOOK_VALID) {
        bankbook_emit(out, command, BANKBOOK_TEXT_SET, &part, sizeof part);
        return;
    }
    memset(&rejected, 0, sizeof rejected);
    rejected.id = line;
    rejected.reason = problem;
    rejected.field = part.field;
    bankbook_refuse(out, command, &rejected);
}
