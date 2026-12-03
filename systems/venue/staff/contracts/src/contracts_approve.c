#include <stdbool.h>
#include <string.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

static staff_schedule_row row_at(const contracts_approval_run *run, uint32_t index) {
    staff_schedule_row row;
    memcpy(&row, run->tail + (size_t)index * sizeof row, sizeof row);
    return row;
}

static uint8_t request_problem(const contracts_approval_run *run) {
    const staff_approve *request = run->request;
    if (run->caller == 0 || run->seconds <= 0 || request->reserved != 0) return STAFF_CONTRACT_REASON_BAD_FIELD;
    if (request->late != (contracts_late(request->month_day, run->seconds) ? 1u : 0u)) {
        return STAFF_CONTRACT_REASON_BAD_FIELD;
    }
    return CONTRACTS_VALID;
}

static uint8_t rows_problem(const contracts_approval_run *run) {
    const staff_approve *request = run->request;
    if (request->row_count > CONTRACTS_STAGING_CAP) return STAFF_CONTRACT_REASON_FULL;
    if (run->tail_bytes != (uint32_t)request->row_count * sizeof(staff_schedule_row)) {
        return STAFF_CONTRACT_REASON_BAD_FIELD;
    }
    for (uint32_t index = 0; index < request->row_count; index++) {
        staff_schedule_row row = row_at(run, index);
        if (!contracts_row_ok(&row)) return STAFF_CONTRACT_REASON_BAD_FIELD;
    }
    return CONTRACTS_VALID;
}

static uint8_t fields_problem(const contracts_approval_run *run) {
    uint8_t problem = request_problem(run);
    if (problem == CONTRACTS_VALID) problem = rows_problem(run);
    if (problem != CONTRACTS_VALID) return problem;
    return contracts_month_ok(run->request->month_day) ? CONTRACTS_VALID : STAFF_CONTRACT_REASON_BAD_DATE;
}

static bool people_known(const contracts_scene *scene, const contracts_approval_run *run) {
    for (uint32_t index = 0; index < run->request->row_count; index++) {
        staff_schedule_row row = row_at(run, index);
        if (!venue_people_exists(scene->people, row.person)) return false;
    }
    return true;
}

static bool staged_match(const contracts_approval_run *run) {
    const staff_approve *request = run->request;
    staff_schedule_row previous = {0};
    uint64_t hash = contracts_hash_start();
    if (request->row_count == 0 || request->shifts != request->row_count) return false;
    for (uint32_t index = 0; index < request->row_count; index++) {
        staff_schedule_row row = row_at(run, index);
        if (index > 0 && !contracts_row_before(&previous, &row)) return false;
        hash = contracts_hash_row(hash, &row);
        previous = row;
    }
    return hash == request->hash;
}

static bool room_for(const contracts_book *book, const staff_approve *request) {
    const staff_approval *held = contracts_approval_of(book, request->month_day);
    uint32_t replaced = held == NULL ? 0 : held->shifts;
    if (held == NULL && contracts_approvals_used(book) >= CONTRACTS_APPROVALS_CAP) return false;
    if (replaced > book->n_rows || book->n_rows > CONTRACTS_ROWS_CAP) return false;
    return book->n_rows - replaced + request->row_count <= CONTRACTS_ROWS_CAP;
}

static uint8_t approve_problem(const contracts_scene *scene, const contracts_approval_run *run) {
    uint8_t problem = fields_problem(run);
    if (problem != CONTRACTS_VALID) return problem;
    if (!people_known(scene, run)) return STAFF_CONTRACT_REASON_UNKNOWN;
    if (!staged_match(run)) return STAFF_CONTRACT_REASON_STAGING;
    return room_for(scene->book, run->request) ? CONTRACTS_VALID : STAFF_CONTRACT_REASON_FULL;
}

static bool emit_batches(ev_out *out, const contracts_approval_run *run) {
    uint32_t count = run->request->row_count;
    for (uint32_t offset = 0; offset < count; offset += CONTRACTS_BATCH_ROWS) {
        uint32_t part = count - offset < CONTRACTS_BATCH_ROWS ? count - offset : CONTRACTS_BATCH_ROWS;
        staff_planned planned = {.month_day = run->request->month_day, .index = (uint16_t)offset,
                                 .row_count = (uint16_t)part};
        unsigned char *tail = contracts_emit_planned(out, &planned, part * (uint32_t)sizeof(staff_schedule_row));
        if (tail == NULL) return false;
        memcpy(tail, run->tail + (size_t)offset * sizeof(staff_schedule_row), part * sizeof(staff_schedule_row));
        ev_commit(out);
    }
    return true;
}

static void approve_decided(ev_out *out, const contracts_request *request, const contracts_approval_run *run) {
    const staff_approve *asked = run->request;
    staff_approval approval = {.hash = asked->hash, .month_day = asked->month_day, .person = run->caller,
                               .shifts = asked->row_count, .minutes = asked->minutes, .late = asked->late};
    contracts_result result = {.outcome = STAFF_OUTCOME_CHANGED, .person = run->caller,
                               .month_day = asked->month_day, .shifts = asked->row_count,
                               .minutes = asked->minutes, .late = asked->late};
    if (!emit_batches(out, run) || !contracts_emit_fact(out, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval)) return;
    (void)contracts_answer(out, request, &result);
}

void contracts_on_approve(const ev_view *view, const ev_head *head, const staff_approve *event, ev_out *out) {
    contracts_scene scene;
    contracts_request request = {.call = &event->call, .command = STAFF_CONTRACT_COMMAND_APPROVE};
    contracts_approval_run run = {.request = event, .caller = event->call.ticket.person,
                                  .seconds = contracts_seconds_of(head->time_us)};
    contracts_result result = {.person = event->call.ticket.person, .month_day = event->month_day,
                               .subject = (uint32_t)event->month_day};
    if (!contracts_open_scene(&scene, view) || !contracts_call_holds(&event->call)) return;
    run.tail = ev_view_tail(view, &run.tail_bytes);
    result.reason = approve_problem(&scene, &run);
    if (result.reason != CONTRACTS_VALID) {
        (void)contracts_refuse(out, &request, &result);
        return;
    }
    approve_decided(out, &request, &run);
}
