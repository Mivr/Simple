#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/shifts/src/shifts_glue.h"

bool shifts_refuse(ev_out *out, const shifts_request *request, const shifts_problem *problem) {
    staff_shift_refusal refusal = {.command = request->command, .reason = problem->reason,
                                   .position = problem->position, .slot = problem->slot, .person = problem->person};
    if (request->subject != NULL) {
        memcpy(refusal.subject, request->subject, STAFF_ID_BYTES);
    } else {
        refusal.subject[0] = request->hint;
    }
    if (!shifts_emit_rejected(out, &refusal)) return false;
    return shifts_answer(out, request, STAFF_OUTCOME_REFUSED, problem);
}

bool shifts_answer(ev_out *out, const shifts_request *request, uint8_t outcome, const shifts_problem *problem) {
    staff_answered_shifts answered = {.call = *request->call, .person = problem->person, .holder = problem->holder, .outcome = outcome,
                                      .reason = problem->reason, .slot = problem->slot,
                                      .position = problem->position != 0 ? problem->position : request->hint};
    unsigned char *tail;
    if (request->subject != NULL) memcpy(answered.series, request->subject, STAFF_ID_BYTES);
    tail = shifts_emit_answered(out, &answered, 0);
    if (tail == NULL) return false;
    ev_commit(out);
    return true;
}
