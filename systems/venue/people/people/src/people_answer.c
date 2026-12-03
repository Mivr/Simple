#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/people/people/src/people_glue.h"

bool people_reject(ev_out *out, const people_request *request, const people_problem *problem) {
    people_rejected rejected = {.person = problem->person, .holder = problem->holder, .request = request->kind,
                                .reason = problem->reason};
    return people_emit_people_rejected(out, &rejected);
}

bool people_answer(ev_out *out, const people_request *request, uint8_t outcome, const people_problem *problem) {
    bool taken = problem->reason == PEOPLE_REJECT_EMAIL_TAKEN;
    core_str_t text = taken ? request->text : (core_str_t){NULL, 0};
    people_answered answered = {.call = *request->call, .person = problem->person, .holder = problem->holder,
                                .text_bytes = (uint16_t)text.len, .outcome = outcome, .reason = problem->reason,
                                .name_given = request->name_given, .email_given = request->email_given};
    unsigned char *tail = people_emit_people_answered(out, &answered, (uint32_t)text.len);
    if (tail == NULL) return false;
    if (text.len > 0) memcpy(tail, text.ptr, text.len);
    ev_commit(out);
    return true;
}

bool people_refuse(ev_out *out, const people_request *request, const people_problem *problem) {
    if (!people_reject(out, request, problem)) return false;
    return people_answer(out, request, PEOPLE_OUTCOME_REFUSED, problem);
}

bool people_known(ev_out *out, uint64_t conn, uint32_t person, core_str_t email) {
    caller_known known = {.conn = conn, .person = person, .email_bytes = (uint16_t)email.len};
    unsigned char *tail = people_emit_caller_known(out, &known, (uint32_t)email.len);
    if (tail == NULL) return false;
    if (email.len > 0) memcpy(tail, email.ptr, email.len);
    ev_commit(out);
    return true;
}

bool people_gone(ev_out *out, uint32_t person) {
    caller_gone gone = {.person = person};
    return people_emit_caller_gone(out, &gone);
}

bool people_emit_new_person(ev_out *out, uint32_t person, core_str_t name, core_str_t email) {
    core_str_t shown = name.len > 0 ? name : people_local_part(email);
    people_added added = {.person = person, .name_bytes = (uint16_t)shown.len, .email_bytes = (uint16_t)email.len};
    unsigned char *tail = people_emit_people_added(out, &added, (uint32_t)(shown.len + email.len));
    if (tail == NULL) return false;
    if (shown.len > 0) memcpy(tail, shown.ptr, shown.len);
    if (email.len > 0) memcpy(tail + shown.len, email.ptr, email.len);
    ev_commit(out);
    return true;
}
