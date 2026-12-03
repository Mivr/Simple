#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

static bool emit_fixed(ev_out *out, uint16_t kind, const void *event, uint32_t bytes) {
    unsigned char *payload = ev_reserve(out, kind, bytes);
    if (payload == NULL) return false;
    memcpy(payload, event, bytes);
    ev_commit(out);
    return true;
}

bool contracts_emit_contract_set(ev_out *out, const staff_contract *event) {
    return emit_fixed(out, STAFF_CONTRACTS_CONTRACT_SET, event, sizeof *event);
}

bool contracts_emit_role_set(ev_out *out, const staff_role *event) {
    return emit_fixed(out, STAFF_CONTRACTS_ROLE_SET, event, sizeof *event);
}

bool contracts_emit_approved(ev_out *out, const staff_approval *event) {
    return emit_fixed(out, STAFF_CONTRACTS_APPROVED, event, sizeof *event);
}

bool contracts_emit_rejected(ev_out *out, const staff_contract_refusal *event) {
    return emit_fixed(out, STAFF_CONTRACTS_REJECTED, event, sizeof *event);
}

bool contracts_emit_answered(ev_out *out, const staff_answered_records *event) {
    return emit_fixed(out, STAFF_ANSWERED_RECORDS, event, sizeof *event);
}

unsigned char *contracts_emit_planned(ev_out *out, const staff_planned *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, STAFF_CONTRACTS_PLANNED_SET, STAFF_PLANNED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool contracts_answer(ev_out *out, const contracts_request *request, const contracts_result *result) {
    staff_answered_records answered = {.call = *request->call, .person = result->person,
                                       .month_day = result->month_day, .shifts = result->shifts,
                                       .minutes = result->minutes, .contract = result->contract,
                                       .position = result->position, .role = result->role, .late = result->late,
                                       .outcome = result->outcome, .reason = result->reason};
    return contracts_emit_answered(out, &answered);
}

bool contracts_refuse(ev_out *out, const contracts_request *request, const contracts_result *result) {
    staff_contract_refusal refusal = {.subject = result->subject, .command = request->command,
                                      .reason = result->reason, .person = result->person};
    contracts_result refused = *result;
    if (!contracts_emit_rejected(out, &refusal)) return false;
    refused.outcome = STAFF_OUTCOME_REFUSED;
    return contracts_answer(out, request, &refused);
}

staff_contract contracts_contract_of_request(const staff_put_contract *event) {
    staff_contract contract = {.contract = event->contract, .kind = event->kind,
                               .reference_months = event->reference_months, .person = event->person,
                               .start_day = event->start_day, .end_day = event->end_day,
                               .daily_minutes = event->daily_minutes, .break_minutes = event->break_minutes,
                               .flags = event->flags, .register_day = event->register_day,
                               .medical_day = event->medical_day, .period_start_day = event->period_start_day,
                               .position = event->position};
    memcpy(contract.reserved, event->reserved, sizeof contract.reserved);
    return contract;
}
