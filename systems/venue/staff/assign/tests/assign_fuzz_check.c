#include <string.h>

#include "systems/venue/staff/assign/tests/assign_fuzz_world.h"

fuzz_expect fuzz_model(const shifts_roster *before, const fuzz_record *record) {
    staff_put_shift put;
    staff_shift_key key;
    call_request call;
    size_t tail_bytes = record->len - record->fixed_bytes;
    memcpy(&call, fuzz_payload, sizeof call);
    if (!fuzz_call_holds(&call)) return (fuzz_expect){0};
    if (record->kind == STAFF_SHIFTS_ASSIGN || record->kind == STAFF_SHIFTS_ADD) {
        fuzz_put_input input = {.put = &put, .tail = fuzz_payload + sizeof put, .tail_bytes = tail_bytes,
                                .adding = record->kind == STAFF_SHIFTS_ADD};
        memcpy(&put, fuzz_payload, sizeof put);
        return fuzz_model_put(before, &input);
    }
    memcpy(&key, fuzz_payload, sizeof key);
    return fuzz_model_key(before, &key, record->kind == STAFF_SHIFTS_REMOVE);
}

static staff_answered_shifts answer_at(uint32_t index) {
    staff_answered_shifts answered;
    assign_fuzz_require(assign_fuzz_out_kind(index) == STAFF_ANSWERED_SHIFTS);
    memcpy(&answered, assign_fuzz_out_payload(index), sizeof answered);
    return answered;
}

static staff_shift_refusal refusal_at(uint32_t index) {
    staff_shift_refusal refusal;
    assign_fuzz_require(assign_fuzz_out_kind(index) == STAFF_SHIFTS_REJECTED);
    memcpy(&refusal, assign_fuzz_out_payload(index), sizeof refusal);
    return refusal;
}

static void check_refusal(const fuzz_expect *expect, uint16_t command) {
    staff_shift_refusal refusal;
    staff_answered_shifts answered;
    assign_fuzz_require(assign_fuzz_out_count() == 2);
    refusal = refusal_at(0);
    answered = answer_at(1);
    assign_fuzz_require(refusal.command == command && refusal.reason == expect->reason);
    assign_fuzz_require(answered.outcome == STAFF_OUTCOME_REFUSED && answered.reason == expect->reason);
    assign_fuzz_require(answered.position == refusal.position && answered.slot == refusal.slot && answered.person == refusal.person);
    if (!expect->place_free) assign_fuzz_require(refusal.position == expect->position && refusal.slot == expect->slot);
    if (expect->reason != STAFF_SHIFT_REASON_MALFORMED) assign_fuzz_require(refusal.person == expect->person);
}

static uint32_t check_row(const fuzz_expect *expect, uint32_t index) {
    staff_shift_row row;
    if (!expect->row_emitted) return index;
    assign_fuzz_require(assign_fuzz_out_kind(index) == STAFF_SHIFTS_ROW_SET);
    memcpy(&row, assign_fuzz_out_payload(index), sizeof row);
    assign_fuzz_require(memcmp(&row, &expect->row, sizeof row) == 0);
    return index + 1u;
}

static uint32_t check_drop(const fuzz_expect *expect, uint32_t index) {
    staff_row_drop drop;
    if (!expect->dropped) return index;
    assign_fuzz_require(assign_fuzz_out_kind(index) == STAFF_SHIFTS_ROW_DROPPED);
    memcpy(&drop, assign_fuzz_out_payload(index), sizeof drop);
    assign_fuzz_require(drop.position == expect->position && drop.slot == expect->slot);
    return index + 1u;
}

static uint32_t check_note(const fuzz_expect *expect, uint32_t index) {
    staff_note note;
    staff_shift_refusal refusal;
    if (expect->note_emitted) {
        assign_fuzz_require(assign_fuzz_out_kind(index) == STAFF_SHIFTS_NOTE_SET);
        memcpy(&note, assign_fuzz_out_payload(index), sizeof note);
        assign_fuzz_require(note.position == expect->position && note.slot == expect->slot);
        return index + 1u;
    }
    if (expect->note_outcome != STAFF_NOTE_REFUSED) return index;
    refusal = refusal_at(index);
    assign_fuzz_require(refusal.command == STAFF_SHIFT_COMMAND_PUT_NOTE && refusal.reason == expect->note_reason);
    assign_fuzz_require(refusal.position == expect->position && refusal.slot == expect->slot);
    return index + 1u;
}

static void check_changed(const fuzz_expect *expect) {
    staff_answered_shifts answered;
    uint32_t index = check_note(expect, check_drop(expect, check_row(expect, 0)));
    assign_fuzz_require(assign_fuzz_out_count() == index + 1u);
    answered = answer_at(index);
    assign_fuzz_require(answered.outcome == expect->outcome && answered.reason == 0);
    assign_fuzz_require(answered.position == expect->position && answered.slot == expect->slot);
    assign_fuzz_require(answered.note_outcome == expect->note_outcome && answered.note_reason == expect->note_reason);
    if (expect->outcome != STAFF_OUTCOME_UNCHANGED || expect->row_emitted == false) {
        assign_fuzz_require(answered.person == expect->person);
    }
}

static void check_state(const shifts_roster *before, const fuzz_expect *expect, bool folded) {
    const shifts_roster *after = assign_bench_roster();
    if (!folded) {
        assign_fuzz_require(memcmp(before, after, sizeof *before) == 0);
        return;
    }
    assign_fuzz_require(after->n_unapplied == before->n_unapplied);
    if (expect->reason != 0 || expect->note_outcome == STAFF_NOTE_REFUSED) {
        assign_fuzz_require(after->n_rejected == (before->n_rejected < UINT32_MAX ? before->n_rejected + 1u : UINT32_MAX));
    } else {
        assign_fuzz_require(after->n_rejected == before->n_rejected);
    }
}

void fuzz_check(const shifts_roster *before, const fuzz_record *record, bool folded) {
    fuzz_expect expect = fuzz_model(before, record);
    bool keyed = record->kind == STAFF_SHIFTS_UNASSIGN || record->kind == STAFF_SHIFTS_REMOVE;
    uint16_t command = keyed ? (record->kind == STAFF_SHIFTS_UNASSIGN ? STAFF_SHIFT_COMMAND_UNASSIGN : STAFF_SHIFT_COMMAND_REMOVE)
                             : (record->kind == STAFF_SHIFTS_ASSIGN ? STAFF_SHIFT_COMMAND_ASSIGN : STAFF_SHIFT_COMMAND_ADD);
    if (!expect.answers) {
        assign_fuzz_require(assign_fuzz_out_count() == 0);
        check_state(before, &expect, folded);
        return;
    }
    if (expect.reason != 0) check_refusal(&expect, command);
    else check_changed(&expect);
    check_state(before, &expect, folded);
}
