#include "systems/club/notify/alerts/src/notify_internal.h"

enum { NOTIFY_NOTE_FINE = 0 };

static bool part_fields_ok(const textparts_part_t *part, uint32_t *notification) {
    bool owner_read = club_id_to_u32(part->owner, notification);
    return owner_read && textparts_part_ok(part) && part->field == NOTIFY_FIELD_NOTE;
}

static uint8_t order_problem(const textparts_state_t *state, const textparts_part_t *part) {
    if (part->part == 0) return NOTIFY_NOTE_FINE;
    if (part->part != state->next_part || part->n_parts != state->n_parts) return NOTIFY_REJECT_NOTE_ORDER;
    return NOTIFY_NOTE_FINE;
}

static uint8_t length_problem(const textparts_state_t *state, const textparts_part_t *part, uint16_t note_len) {
    uint32_t total = (part->part == 0 ? 0u : state->len) + part->len;
    if (total > note_len) return NOTIFY_REJECT_NOTE_LENGTH;
    if (part->part + 1u == part->n_parts && total != note_len) return NOTIFY_REJECT_NOTE_LENGTH;
    return NOTIFY_NOTE_FINE;
}

static uint8_t record_problem(const notify_record_t *record, const notify_note_ref_t *ref,
                              const textparts_part_t *part) {
    uint8_t problem;
    if (record->state == NOTIFY_STATE_OPEN) return NOTIFY_REJECT_NOT_DONE;
    if (record->note_len == 0) return NOTIFY_REJECT_NO_NOTE;
    if (textparts_complete(&ref->state)) return NOTIFY_REJECT_NOTE_DONE;
    problem = order_problem(&ref->state, part);
    if (problem != NOTIFY_NOTE_FINE) return problem;
    return length_problem(&ref->state, part, record->note_len);
}

static uint8_t note_problem(const notify_slice_t *slice, const notify_notes_t *notes,
                            const textparts_part_t *part, uint32_t *notification) {
    if (!part_fields_ok(part, notification)) return NOTIFY_REJECT_BAD_FIELD;
    if (*notification > slice->n_records || *notification > NOTIFY_CAP) return NOTIFY_REJECT_UNKNOWN;
    return record_problem(&slice->records[*notification - 1u], &notes->refs[*notification - 1u], part);
}

void notify_react_note(const notify_slice_t *slice, const notify_notes_t *notes, const ev_t *input,
                       rx_emit_t *out) {
    textparts_part_t part;
    uint32_t notification = 0;
    uint8_t problem;
    if (!ev_get(input, notify_row(NOTIFY_PUT_NOTE), &part, sizeof part)) {
        notify_refuse(out, input, 0, NOTIFY_REJECT_BAD_FIELD);
        return;
    }
    problem = note_problem(slice, notes, &part, &notification);
    if (problem != NOTIFY_NOTE_FINE) {
        notify_refuse(out, input, notification, problem);
        return;
    }
    notify_reply(out, input, NOTIFY_NOTE_SET, &part, sizeof part);
}
