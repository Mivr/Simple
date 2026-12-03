#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

static uint8_t note_reason(const assign_put_run *run, shifts_place place) {
    const shifts_roster *roster = run->world.reader.roster;
    if (!shifts_text_ok(run->note)) return STAFF_SHIFT_REASON_BAD_TEXT;
    if (run->note.len != 0 && !shifts_note_has_room(roster, run->put->event, place)) return STAFF_SHIFT_REASON_FULL_NOTES;
    return 0;
}

static bool note_changes(const assign_put_run *run, shifts_place place) {
    core_str_t held = shifts_note_of(run->world.reader.roster, run->put->event, place.position, place.slot);
    if (run->note.len == 0) return held.len != 0;
    return held.len != run->note.len || memcmp(held.ptr, run->note.ptr, held.len) != 0;
}

static bool emit_note(ev_out *out, const assign_put_run *run, shifts_place place) {
    staff_note fact = {.position = place.position, .slot = place.slot, .note_bytes = (uint16_t)run->note.len};
    unsigned char *tail;
    memcpy(fact.event, run->put->event, STAFF_ID_BYTES);
    tail = assign_emit_note_set(out, &fact, (uint32_t)run->note.len);
    if (tail == NULL) return false;
    if (run->note.len > 0) memcpy(tail, run->note.ptr, run->note.len);
    ev_commit(out);
    return true;
}

static bool refuse_note(ev_out *out, const assign_put_run *run, assign_result *result, uint8_t reason) {
    assign_request request = run->request;
    assign_problem problem = {.reason = reason, .position = result->place.position, .slot = result->place.slot};
    request.command = STAFF_SHIFT_COMMAND_PUT_NOTE;
    result->note_outcome = STAFF_NOTE_REFUSED;
    result->note_reason = reason;
    return assign_reject(out, &request, &problem);
}

static bool settle_note(ev_out *out, const assign_put_run *run, assign_result *result) {
    shifts_place place = {result->place.position, result->place.slot};
    uint8_t reason = note_reason(run, place);
    if (reason != 0) return refuse_note(out, run, result, reason);
    if (!note_changes(run, place)) {
        result->note_outcome = STAFF_NOTE_UNCHANGED;
        return true;
    }
    result->note_outcome = run->note.len == 0 ? STAFF_NOTE_CLEARED : STAFF_NOTE_SET;
    return emit_note(out, run, place);
}

bool assign_conclude(ev_out *out, const assign_put_run *run, assign_result *result) {
    if (run->put->note_given != 0 && !settle_note(out, run, result)) return false;
    return assign_answer(out, &run->request, result);
}
