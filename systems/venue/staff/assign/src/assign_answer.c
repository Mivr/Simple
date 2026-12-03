#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/assign/src/assign_glue.h"

staff_shift_row assign_row_fact(const uint8_t event[STAFF_ID_BYTES], const shifts_row *row) {
    staff_shift_row fact = {.position = row->position, .slot = row->slot, .flags = row->flags, .person = row->person,
                            .start_offset = row->start_offset, .end_offset = row->end_offset,
                            .pay_cents = row->pay_cents};
    memcpy(fact.event, event, STAFF_ID_BYTES);
    return fact;
}

bool assign_emit_row(ev_out *out, const uint8_t event[STAFF_ID_BYTES], const shifts_row *row) {
    staff_shift_row fact = assign_row_fact(event, row);
    return assign_emit_row_set(out, &fact);
}

bool assign_reject(ev_out *out, const assign_request *request, const assign_problem *problem) {
    staff_shift_refusal refusal = {.command = request->command, .reason = problem->reason,
                                   .position = problem->position, .slot = problem->slot, .person = problem->person};
    memcpy(refusal.subject, request->event, STAFF_ID_BYTES);
    return assign_emit_rejected(out, &refusal);
}

bool assign_refuse(ev_out *out, const assign_request *request, const assign_problem *problem) {
    assign_result result = {.outcome = STAFF_OUTCOME_REFUSED, .place = *problem};
    if (!assign_reject(out, request, problem)) return false;
    return assign_answer(out, request, &result);
}

bool assign_answer(ev_out *out, const assign_request *request, const assign_result *result) {
    staff_answered_shifts answered = {.call = *request->call, .person = result->place.person,
                                      .outcome = result->outcome, .reason = result->place.reason,
                                      .position = result->place.position, .slot = result->place.slot,
                                      .note_outcome = result->note_outcome, .note_reason = result->note_reason};
    memcpy(answered.event, request->event, STAFF_ID_BYTES);
    return assign_emit_answered(out, &answered);
}
