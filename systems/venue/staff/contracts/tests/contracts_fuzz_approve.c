#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_fuzz.h"

static bool late_ok(const staff_approve *request, int64_t seconds) {
    bool late = eutime_local_day(seconds, 7200) >= request->month_day;
    return request->late == (late ? 1u : 0u);
}

static uint8_t request_reason(const staff_approve *request, int64_t seconds) {
    if (request->call.ticket.person == 0 || seconds <= 0 || request->reserved != 0) return STAFF_CONTRACT_REASON_BAD_FIELD;
    return late_ok(request, seconds) ? 0 : STAFF_CONTRACT_REASON_BAD_FIELD;
}

static uint8_t rows_reason(const staff_approve *request, const staff_schedule_row *rows, uint32_t tail_rows) {
    if (request->row_count > FUZZ_STAGING) return STAFF_CONTRACT_REASON_FULL;
    if (tail_rows != request->row_count) return STAFF_CONTRACT_REASON_BAD_FIELD;
    for (uint32_t index = 0; index < request->row_count; index++) {
        fuzz_row row = fuzz_row_of(&rows[index]);
        if (!fuzz_row_ok(&row) || rows[index].reserved != 0 || rows[index].reserved_tail != 0) {
            return STAFF_CONTRACT_REASON_BAD_FIELD;
        }
    }
    return fuzz_month_ok(request->month_day) ? 0 : STAFF_CONTRACT_REASON_BAD_DATE;
}

static bool before(const staff_schedule_row *left, const staff_schedule_row *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

static bool staged_ok(const staff_approve *request, const staff_schedule_row *rows) {
    if (request->row_count == 0 || request->shifts != request->row_count) return false;
    for (uint32_t index = 1; index < request->row_count; index++) {
        if (!before(&rows[index - 1u], &rows[index])) return false;
    }
    return fuzz_hash(rows, request->row_count) == request->hash;
}

static uint8_t room_reason(const staff_approve *request) {
    uint32_t replaced = 0;
    bool held = false;
    for (uint32_t index = 0; index < fuzz_state.n_approvals; index++) {
        if (fuzz_state.approval[index].month == request->month_day) {
            held = true;
            replaced = fuzz_state.approval[index].shifts;
        }
    }
    if (!held && fuzz_state.n_approvals >= FUZZ_APPROVALS) return STAFF_CONTRACT_REASON_FULL;
    if (replaced > fuzz_state.n_rows) return STAFF_CONTRACT_REASON_FULL;
    return (uint64_t)fuzz_state.n_rows - replaced + request->row_count > FUZZ_ROWS ? STAFF_CONTRACT_REASON_FULL : 0;
}

static uint8_t approve_reason(const staff_approve *request, const staff_schedule_row *rows, uint32_t tail_rows,
                              int64_t seconds) {
    uint8_t reason = request_reason(request, seconds);
    if (reason == 0) reason = rows_reason(request, rows, tail_rows);
    if (reason != 0) return reason;
    for (uint32_t index = 0; index < request->row_count; index++) {
        if (rows[index].person < 1 || rows[index].person > FUZZ_PEOPLE) return STAFF_CONTRACT_REASON_UNKNOWN;
    }
    if (!staged_ok(request, rows)) return STAFF_CONTRACT_REASON_STAGING;
    return room_reason(request);
}

static void expect_batches(const staff_approve *request, const staff_schedule_row *rows) {
    for (uint32_t offset = 0; offset < request->row_count; offset += FUZZ_BATCH) {
        uint32_t part = request->row_count - offset < FUZZ_BATCH ? request->row_count - offset : FUZZ_BATCH;
        staff_planned planned = {.month_day = request->month_day, .index = (uint16_t)offset, .row_count = (uint16_t)part};
        fuzz_fact *fact = &fuzz_wanted.fact[fuzz_wanted.fact_count++];
        fact->kind = STAFF_CONTRACTS_PLANNED_SET;
        fact->len = (uint32_t)sizeof planned + part * 32u;
        memcpy(fact->bytes, &planned, sizeof planned);
        memcpy(fact->bytes + sizeof planned, &rows[offset], part * 32u);
    }
}

static void expect_accepted(const staff_approve *request, const staff_schedule_row *rows) {
    staff_approval approval = {.hash = request->hash, .month_day = request->month_day,
                               .person = request->call.ticket.person, .shifts = request->row_count,
                               .minutes = request->minutes, .late = request->late};
    fuzz_fact *fact;
    expect_batches(request, rows);
    fact = &fuzz_wanted.fact[fuzz_wanted.fact_count++];
    fact->kind = STAFF_CONTRACTS_APPROVED;
    fact->len = sizeof approval;
    memcpy(fact->bytes, &approval, sizeof approval);
    fuzz_wanted.answer.outcome = STAFF_OUTCOME_CHANGED;
    fuzz_wanted.answer.shifts = request->row_count;
    fuzz_wanted.answer.minutes = request->minutes;
    fuzz_wanted.answer.late = request->late;
}

static void expect_refused(const staff_approve *request, uint8_t reason) {
    staff_contract_refusal refusal = {.subject = (uint32_t)request->month_day,
                                      .command = STAFF_CONTRACT_COMMAND_APPROVE, .reason = reason,
                                      .person = request->call.ticket.person};
    fuzz_fact *fact = &fuzz_wanted.fact[fuzz_wanted.fact_count++];
    fact->kind = STAFF_CONTRACTS_REJECTED;
    fact->len = sizeof refusal;
    memcpy(fact->bytes, &refusal, sizeof refusal);
    fuzz_wanted.answer.outcome = STAFF_OUTCOME_REFUSED;
    fuzz_wanted.answer.reason = reason;
}

void fuzz_decide_approve(const staff_approve *request, const fuzz_tail *tail, int64_t time_us) {
    const staff_schedule_row *rows = tail->rows;
    int64_t seconds = time_us == INT64_MIN ? INT64_MIN : time_us / 1000000;
    uint32_t tail_rows = tail->count;
    uint8_t reason;
    memset(&fuzz_wanted, 0, sizeof fuzz_wanted);
    fuzz_wanted.answer.call = request->call;
    fuzz_wanted.dropped = !fuzz_call_ok(&request->call);
    if (fuzz_wanted.dropped) return;
    fuzz_wanted.answer.person = request->call.ticket.person;
    fuzz_wanted.answer.month_day = request->month_day;
    reason = approve_reason(request, rows, tail_rows, seconds);
    if (reason == 0) expect_accepted(request, rows);
    else expect_refused(request, reason);
    fuzz_wanted.reason = reason;
}
