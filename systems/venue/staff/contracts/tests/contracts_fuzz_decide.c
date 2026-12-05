#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

fuzz_expect fuzz_wanted;

static void add_fact(uint16_t kind, const void *bytes, uint32_t len) {
    fuzz_fact *fact = &fuzz_wanted.fact[fuzz_wanted.fact_count++];
    fact->kind = kind;
    fact->len = len;
    memcpy(fact->bytes, bytes, len);
}

static void start_expect(const call_request *call) {
    memset(&fuzz_wanted, 0, sizeof fuzz_wanted);
    fuzz_wanted.answer.call = *call;
}

bool fuzz_call_ok(const call_request *call) {
    if (call->ticket.tool > 159 || call->ticket.reserved != 0 || call->ticket.caller < 1 || call->ticket.caller > 3) {
        return false;
    }
    if (call->args_bytes > 65472 || call->address.system < 1 || call->address.system > 16) return false;
    return call->address.slot >= 1 && call->address.slot <= 5;
}

static void refuse(uint32_t subject, uint8_t command, uint8_t reason, uint32_t person) {
    staff_contract_refusal refusal = {.subject = subject, .command = command, .reason = reason, .person = person};
    add_fact(STAFF_CONTRACTS_REJECTED, &refusal, sizeof refusal);
    fuzz_wanted.outcome = STAFF_OUTCOME_REFUSED;
    fuzz_wanted.reason = reason;
}

static bool hours_ok(const staff_put_contract *request) {
    if (request->kind == STAFF_KIND_PART_TIME) return request->daily_minutes >= 60 && request->daily_minutes <= 479;
    if (request->kind == STAFF_KIND_FULL_TIME) return request->daily_minutes == 480;
    return request->daily_minutes == 0;
}

static bool reference_ok(const staff_put_contract *request) {
    if (request->reference_months > 4) return false;
    if (request->reference_months == 0) return request->period_start_day == 0;
    if (request->kind != STAFF_KIND_PART_TIME && request->kind != STAFF_KIND_FULL_TIME) return false;
    return fuzz_month_ok(request->period_start_day);
}

static bool fields_ok(const staff_put_contract *request) {
    uint8_t zero[7] = {0};
    if (request->kind < 1 || request->kind > 4 || !hours_ok(request) || !reference_ok(request)) return false;
    return request->break_minutes <= 60 && (request->flags & ~1u) == 0 && memcmp(request->reserved, zero, 7) == 0;
}

static bool day_ok(int32_t day) {
    return day >= 10957 && day <= 47481;
}

static bool dates_ok(const staff_put_contract *request) {
    if (!day_ok(request->start_day) || (request->end_day != 0 && !day_ok(request->end_day))) return false;
    if (request->end_day != 0 && request->end_day < request->start_day) return false;
    if (request->register_day != 0 && !day_ok(request->register_day)) return false;
    return request->medical_day == 0 || day_ok(request->medical_day);
}

static bool declared(uint8_t kind) {
    return kind >= 1 && kind <= 3;
}

static int32_t last_of(int32_t end_day) {
    return end_day == 0 ? 47481 : end_day;
}

static const fuzz_contract *overlapping(const staff_put_contract *request) {
    if (!declared(request->kind)) return NULL;
    for (uint32_t index = 0; index < fuzz_state.n_contracts; index++) {
        const fuzz_contract *other = &fuzz_state.contract[index];
        if (index + 1u == request->contract || other->person != request->person || !declared(other->kind)) continue;
        if (other->start <= last_of(request->end_day) && request->start_day <= last_of(other->end)) return other;
    }
    return NULL;
}

static uint8_t shape_reason(const staff_put_contract *request) {
    if (!fields_ok(request)) return STAFF_CONTRACT_REASON_BAD_FIELD;
    return dates_ok(request) ? 0 : STAFF_CONTRACT_REASON_BAD_DATE;
}

static uint8_t known_reason(const staff_put_contract *request, const fuzz_contract *held) {
    if (request->person < 1 || request->person > FUZZ_PEOPLE) return STAFF_CONTRACT_REASON_UNKNOWN;
    if (request->contract != 0 && held == NULL) return STAFF_CONTRACT_REASON_UNKNOWN;
    if (request->position != 0 && request->position > FUZZ_POSITIONS) return STAFF_CONTRACT_REASON_UNKNOWN;
    return 0;
}

static uint8_t put_reason(const staff_put_contract *request) {
    const fuzz_contract *held = request->contract >= 1 && request->contract <= fuzz_state.n_contracts
                                    ? &fuzz_state.contract[request->contract - 1u]
                                    : NULL;
    uint8_t reason = shape_reason(request);
    if (reason == 0) reason = known_reason(request, held);
    if (reason != 0) return reason;
    if (held != NULL && held->person != request->person) return STAFF_CONTRACT_REASON_FIXED;
    return overlapping(request) != NULL ? STAFF_CONTRACT_REASON_OVERLAP : 0;
}

static bool same_dates(const staff_put_contract *request, const fuzz_contract *held) {
    return held->start == request->start_day && held->end == request->end_day &&
           held->registered == request->register_day && held->medical == request->medical_day &&
           held->period == request->period_start_day;
}

static bool same_as_held(const staff_put_contract *request, const fuzz_contract *held) {
    if (held->kind != request->kind || held->reference != request->reference_months) return false;
    if (held->daily != request->daily_minutes || held->spare_break != request->break_minutes) return false;
    return held->flags == request->flags && held->position == request->position && same_dates(request, held);
}

static void put_fact(const staff_put_contract *request, uint16_t number) {
    staff_contract fact = {.contract = number, .kind = request->kind, .reference_months = request->reference_months,
                           .person = request->person, .start_day = request->start_day, .end_day = request->end_day,
                           .daily_minutes = request->daily_minutes, .break_minutes = request->break_minutes,
                           .flags = request->flags, .register_day = request->register_day,
                           .medical_day = request->medical_day, .period_start_day = request->period_start_day,
                           .position = request->position};
    add_fact(STAFF_CONTRACTS_CONTRACT_SET, &fact, sizeof fact);
}

static void put_answer(const staff_put_contract *request, uint8_t outcome, uint16_t number, uint32_t added) {
    fuzz_wanted.outcome = outcome;
    fuzz_wanted.answer.person = request->person;
    fuzz_wanted.answer.contract = number;
    fuzz_wanted.answer.shifts = added;
    fuzz_wanted.answer.outcome = outcome;
    fuzz_wanted.answer.reason = fuzz_wanted.reason;
}

static void name_other(const staff_put_contract *request, const fuzz_contract *other) {
    fuzz_wanted.answer.shifts = other->number;
    fuzz_wanted.answer.month_day = other->start > request->start_day ? other->start : request->start_day;
}

static void put_accepted(const staff_put_contract *request) {
    const fuzz_contract *held = request->contract != 0 ? &fuzz_state.contract[request->contract - 1u] : NULL;
    if (held != NULL && same_as_held(request, held)) {
        put_answer(request, STAFF_OUTCOME_UNCHANGED, request->contract, 0);
    } else if (held == NULL && fuzz_state.n_contracts >= FUZZ_CONTRACTS) {
        refuse(0, STAFF_CONTRACT_COMMAND_PUT, STAFF_CONTRACT_REASON_FULL, request->person);
        put_answer(request, STAFF_OUTCOME_REFUSED, 0, 0);
    } else {
        uint16_t number = held != NULL ? request->contract : (uint16_t)(fuzz_state.n_contracts + 1u);
        put_fact(request, number);
        put_answer(request, STAFF_OUTCOME_CHANGED, number, held == NULL ? 1u : 0u);
    }
}

void fuzz_decide_put(const staff_put_contract *request) {
    uint8_t reason;
    start_expect(&request->call);
    fuzz_wanted.dropped = !fuzz_call_ok(&request->call);
    if (fuzz_wanted.dropped) return;
    reason = put_reason(request);
    if (reason != 0) {
        refuse(request->contract, STAFF_CONTRACT_COMMAND_PUT, reason, request->person);
        put_answer(request, STAFF_OUTCOME_REFUSED, request->contract, 0);
        if (reason == STAFF_CONTRACT_REASON_OVERLAP) name_other(request, overlapping(request));
    } else {
        put_accepted(request);
    }
}

void fuzz_decide_role(const staff_put_role *request) {
    uint8_t zero[6] = {0};
    uint8_t reason = 0;
    staff_role fact = {.position = request->position, .role = request->role};
    start_expect(&request->call);
    fuzz_wanted.dropped = !fuzz_call_ok(&request->call);
    if (fuzz_wanted.dropped) return;
    fuzz_wanted.answer.position = request->position;
    fuzz_wanted.answer.role = request->role <= 2 ? request->role : 0;
    if (request->role > 2 || memcmp(request->reserved, zero, 6) != 0) reason = STAFF_CONTRACT_REASON_BAD_FIELD;
    else if (request->position < 1 || request->position > FUZZ_POSITIONS) reason = STAFF_CONTRACT_REASON_UNKNOWN;
    if (reason != 0) {
        refuse(request->position, STAFF_CONTRACT_COMMAND_PUT_ROLE, reason, 0);
        fuzz_wanted.answer.outcome = STAFF_OUTCOME_REFUSED;
    } else if (fuzz_state.role[request->position] == request->role) {
        fuzz_wanted.answer.outcome = STAFF_OUTCOME_UNCHANGED;
    } else {
        add_fact(STAFF_CONTRACTS_ROLE_SET, &fact, sizeof fact);
        fuzz_wanted.answer.outcome = STAFF_OUTCOME_CHANGED;
    }
    fuzz_wanted.answer.reason = fuzz_wanted.reason;
}
