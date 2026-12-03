#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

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
