#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/feedback/requests/src/requests_glue.h"

bool requests_answer(ev_out *out, const requests_ask *ask, const feedback_answered *shape) {
    feedback_answered answered = *shape;
    unsigned char *tail;
    answered.call = *ask->call;
    answered.duplicate_of = ask->duplicate_of;
    tail = requests_emit_answered(out, &answered, 0);
    if (tail == NULL) return false;
    ev_commit(out);
    return true;
}

bool requests_refuse(ev_out *out, const requests_ask *ask, uint32_t subject, const requests_problem *problem) {
    feedback_rejected rejected = {.subject = subject, .command = ask->command, .reason = problem->reason,
                                  .field = problem->field};
    feedback_answered answered = {.request = subject, .outcome = FEEDBACK_OUTCOME_REFUSED, .reason = problem->reason};
    if (!requests_emit_rejected(out, &rejected)) return false;
    return requests_answer(out, ask, &answered);
}

bool requests_changed(ev_out *out, const requests_ask *ask, uint32_t request) {
    feedback_answered answered = {.request = request, .outcome = FEEDBACK_OUTCOME_CHANGED};
    return requests_answer(out, ask, &answered);
}

void requests_put_tail(unsigned char *tail, const requests_ask *ask) {
    if (ask->first.len > 0) memcpy(tail, ask->first.ptr, ask->first.len);
    if (ask->second.len > 0) memcpy(tail + ask->first.len, ask->second.ptr, ask->second.len);
}
