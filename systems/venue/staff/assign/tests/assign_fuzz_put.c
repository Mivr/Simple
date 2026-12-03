#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz_world.h"

static size_t lead_length(uint8_t lead) {
    if (lead < 0x80) return 1;
    if (lead < 0xC2) return 0;
    if (lead < 0xE0) return 2;
    if (lead < 0xF0) return 3;
    return lead < 0xF5 ? 4 : 0;
}

static bool second_ok(uint8_t lead, uint8_t second) {
    uint8_t low = lead == 0xE0 ? 0xA0 : lead == 0xF0 ? 0x90 : 0x80;
    uint8_t high = lead == 0xED ? 0x9F : lead == 0xF4 ? 0x8F : 0xBF;
    return second >= low && second <= high;
}

static size_t sequence_bytes(const uint8_t *bytes, size_t count) {
    size_t need = lead_length(bytes[0]);
    if (need == 0 || need > count) return 0;
    if (need > 1 && !second_ok(bytes[0], bytes[1])) return 0;
    for (size_t index = 2; index < need; index++) {
        if (bytes[index] < 0x80 || bytes[index] > 0xBF) return 0;
    }
    return need;
}

bool fuzz_text_valid(const uint8_t *bytes, size_t count) {
    size_t cursor = 0;
    while (cursor < count) {
        size_t step;
        if (bytes[cursor] < 0x20 || bytes[cursor] == 0x7F) return false;
        step = sequence_bytes(bytes + cursor, count - cursor);
        if (step == 0) return false;
        cursor += step;
    }
    return true;
}

static const shifts_note *note_of(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES], uint8_t position,
                                  uint8_t slot) {
    for (uint32_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        const shifts_note *note = &roster->note[index];
        if (note->position == position && note->slot == slot && memcmp(note->event, event, STAFF_ID_BYTES) == 0) return note;
    }
    return NULL;
}

static bool free_note(const shifts_roster *roster) {
    for (uint32_t index = 0; index < SHIFTS_NOTES_CAP; index++) {
        if (roster->note[index].position == 0) return true;
    }
    return false;
}

static size_t note_length(const shifts_note *held) {
    const char *end = memchr(held->text, 0, SHIFTS_NOTE_BYTES);
    return end == NULL ? SHIFTS_NOTE_BYTES : (size_t)(end - held->text);
}

static bool note_differs(const shifts_note *held, const uint8_t *text, size_t bytes) {
    size_t held_bytes = held == NULL ? 0u : note_length(held);
    if (bytes == 0) return held_bytes != 0;
    return held == NULL || held_bytes != bytes || memcmp(held->text, text, bytes) != 0;
}

void fuzz_note_model(const fuzz_world *held, const staff_put_shift *put, const uint8_t *text, fuzz_expect *expect) {
    const shifts_note *current = note_of(held->roster, put->event, expect->position, expect->slot);
    size_t bytes = put->note_bytes;
    if (put->note_given == 0) return;
    if (!fuzz_text_valid(text, bytes) || (bytes != 0 && current == NULL && !free_note(held->roster))) {
        expect->note_outcome = STAFF_NOTE_REFUSED;
        expect->note_reason = fuzz_text_valid(text, bytes) ? STAFF_SHIFT_REASON_FULL_NOTES : STAFF_SHIFT_REASON_BAD_TEXT;
    } else if (!note_differs(current, text, bytes)) {
        expect->note_outcome = STAFF_NOTE_UNCHANGED;
    } else {
        expect->note_outcome = bytes == 0 ? STAFF_NOTE_CLEARED : STAFF_NOTE_SET;
        expect->note_emitted = true;
    }
}

static void refuse(fuzz_expect *expect, uint8_t reason) {
    expect->reason = reason;
    expect->outcome = STAFF_OUTCOME_REFUSED;
}

static shifts_row assign_row(const fuzz_world *held, const staff_put_shift *put) {
    shifts_row row = fuzz_base_row(held, fuzz_shown_at(held, put->position, put->slot));
    row.person = put->person;
    fuzz_apply_fixed(&row, put);
    return row;
}

static bool assign_changes(const fuzz_world *held, const staff_put_shift *put) {
    shifts_row row = assign_row(held, put);
    const shifts_row *existing = fuzz_row_at(held, put->position, put->slot);
    return existing == NULL || memcmp(existing, &row, sizeof row) != 0;
}

static uint8_t assign_reason(const fuzz_world *held, const staff_put_shift *put, fuzz_expect *expect) {
    const shifts_shift *shift = fuzz_shown_at(held, put->position, put->slot);
    uint8_t found[2] = {0, 0};
    unsigned holders = fuzz_holders(held, put->person, (shifts_place){put->position, put->slot}, found);
    uint8_t reason = 0;
    if (shift == NULL) return STAFF_SHIFT_REASON_NO_SHIFT;
    if (shift->person != 0 && shift->person != put->person) {
        expect->person = shift->person;
        return STAFF_SHIFT_REASON_TAKEN;
    }
    if (holders > 0) {
        expect->position = found[0];
        expect->slot = found[1];
        expect->place_free = holders > 1;
        return STAFF_SHIFT_REASON_TWICE;
    }
    reason = fuzz_fixed_reason(held, put);
    if (reason == 0 && fuzz_row_at(held, put->position, put->slot) == NULL) reason = fuzz_room_reason(held);
    if (reason == 0 && assign_changes(held, put)) {
        shifts_row row = assign_row(held, put);
        if (!fuzz_row_fits(&row)) reason = STAFF_SHIFT_REASON_MALFORMED;
    }
    return reason;
}

static void assign_result(const fuzz_world *held, const staff_put_shift *put, fuzz_expect *expect) {
    shifts_row row = assign_row(held, put);
    expect->outcome = STAFF_OUTCOME_UNCHANGED;
    if (assign_changes(held, put)) {
        expect->outcome = STAFF_OUTCOME_CHANGED;
        expect->row_emitted = true;
        memcpy(expect->row.event, put->event, STAFF_ID_BYTES);
        expect->row.position = row.position;
        expect->row.slot = row.slot;
        expect->row.flags = row.flags;
        expect->row.person = row.person;
        expect->row.start_offset = row.start_offset;
        expect->row.end_offset = row.end_offset;
        expect->row.pay_cents = row.pay_cents;
    }
}

static unsigned top_slot(const fuzz_world *held, uint8_t position) {
    unsigned top = 0;
    for (size_t index = 0; index < held->shown_count; index++) {
        if (held->shown[index].position == position && held->shown[index].slot > top) top = held->shown[index].slot;
    }
    for (uint32_t index = 0; held->entry != NULL && index < held->entry->n_rows && index < SHIFTS_PER_EVENT; index++) {
        if (held->entry->row[index].position == position && held->entry->row[index].slot > top) {
            top = held->entry->row[index].slot;
        }
    }
    return top;
}

static void default_offsets(const fuzz_world *held, shifts_row *row);

static shifts_row add_row(const fuzz_world *held, const staff_put_shift *put) {
    shifts_row row = {.position = put->position, .slot = (uint8_t)(top_slot(held, put->position) + 1u),
                      .flags = STAFF_ROW_ADDED, .person = put->person, .pay_cents = STAFF_PAY_NONE};
    default_offsets(held, &row);
    fuzz_apply_fixed(&row, put);
    return row;
}

static uint8_t add_reason(const fuzz_world *held, const staff_put_shift *put, fuzz_expect *expect) {
    uint8_t found[2] = {0, 0};
    unsigned holders = fuzz_holders(held, put->person, (shifts_place){put->position, 0}, found);
    shifts_row row;
    uint8_t reason;
    if (holders > 0) {
        expect->position = found[0];
        expect->slot = found[1];
        expect->place_free = holders > 1;
        return STAFF_SHIFT_REASON_TWICE;
    }
    reason = fuzz_fixed_reason(held, put);
    if (reason != 0) return reason;
    if (held->shown_count >= SHIFTS_PER_EVENT) return STAFF_SHIFT_REASON_FULL_EVENT;
    reason = fuzz_room_reason(held);
    if (reason != 0) return reason;
    if (top_slot(held, put->position) >= 255u) return STAFF_SHIFT_REASON_FULL_EVENT;
    row = add_row(held, put);
    return fuzz_row_fits(&row) ? 0 : STAFF_SHIFT_REASON_MALFORMED;
}

static void default_offsets(const fuzz_world *held, shifts_row *row) {
    const shifts_series *defaults = shifts_defaults_of(held->roster, held->event.series);
    if (held->event.state != SHIFTS_STATE_PLANNED || defaults == NULL || held->event.start_utc < defaults->since_utc) return;
    for (unsigned index = 0; index < defaults->n_lines && index < SHIFTS_LINES_CAP; index++) {
        if (defaults->line[index].position != row->position) continue;
        row->start_offset = defaults->line[index].start_offset;
        row->end_offset = defaults->line[index].end_offset;
        return;
    }
}

static void add_result(const fuzz_world *held, const staff_put_shift *put, fuzz_expect *expect) {
    shifts_row row = add_row(held, put);
    expect->outcome = STAFF_OUTCOME_CHANGED;
    expect->row_emitted = true;
    expect->slot = row.slot;
    memcpy(expect->row.event, put->event, STAFF_ID_BYTES);
    expect->row.position = row.position;
    expect->row.slot = row.slot;
    expect->row.flags = row.flags;
    expect->row.person = row.person;
    expect->row.start_offset = row.start_offset;
    expect->row.end_offset = row.end_offset;
    expect->row.pay_cents = row.pay_cents;
}

fuzz_expect fuzz_model_put(const shifts_roster *before, const fuzz_put_input *input) {
    const staff_put_shift *put = input->put;
    fuzz_expect expect = {.answers = true, .position = put->position, .slot = put->slot, .person = put->person};
    const fuzz_world *held = fuzz_world_load(before, put->event);
    uint8_t reason = fuzz_put_reason(held, put, input->tail_bytes, input->adding);
    if (reason == 0) reason = input->adding ? add_reason(held, put, &expect) : assign_reason(held, put, &expect);
    if (reason != 0) {
        refuse(&expect, reason);
        return expect;
    }
    if (input->adding) add_result(held, put, &expect);
    else assign_result(held, put, &expect);
    fuzz_note_model(held, put, input->tail, &expect);
    return expect;
}
