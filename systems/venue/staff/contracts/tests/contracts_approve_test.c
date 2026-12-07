#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ROWS = 20, SHIFT_MINUTES = 480 };

static staff_schedule_row rows[ROWS];

static int32_t november(void) {
    return contracts_bench_month("2026-11");
}

static int32_t december(void) {
    return contracts_bench_month("2026-12");
}

static void make_rows(const char *first_night, uint16_t count) {
    for (uint16_t index = 0; index < count && index < ROWS; index++) {
        int64_t start = bench_at(first_night, 22, 0) + (int64_t)index * BENCH_DAY;
        uint32_t person = index % 2 == 0 ? BENCH_BEN : BENCH_CAI;
        rows[index] = contracts_bench_row(start, SHIFT_MINUTES, person, (bench_place){BENCH_BAR, 1});
    }
}

static int64_t before_month(int32_t month_day) {
    return bench_at("2026-10-28", 12, 0) + (int64_t)(month_day - november()) * BENCH_DAY;
}

static uint8_t approve(int32_t month_day, uint16_t count) {
    return bench_stage_and_approve(month_day, rows, count, before_month(month_day));
}

static void t_approve_emits_planned_rows_then_approved(ctest_t *test) {
    staff_approval approved;
    staff_answered_records answered;
    CHECK(test, bench_scene());
    make_rows("2026-11-02", 17);
    CHECK_EQ_U64(test, approve(november(), 17), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_count(), 5);
    CHECK_EQ_U64(test, contracts_bench_kind(0), STAFF_CONTRACTS_PLANNED_SET);
    CHECK_EQ_U64(test, contracts_bench_kind(1), STAFF_CONTRACTS_PLANNED_SET);
    CHECK_EQ_U64(test, contracts_bench_kind(2), STAFF_CONTRACTS_PLANNED_SET);
    CHECK_EQ_U64(test, contracts_bench_kind(3), STAFF_CONTRACTS_APPROVED);
    CHECK_EQ_U64(test, contracts_bench_kind(4), STAFF_ANSWERED_RECORDS);
    CHECK_EQ_U64(test, bench_planned_at(0).index, 0);
    CHECK_EQ_U64(test, bench_planned_at(0).row_count, 8);
    CHECK_EQ_U64(test, bench_planned_at(1).index, 8);
    CHECK_EQ_U64(test, bench_planned_at(1).row_count, 8);
    CHECK_EQ_U64(test, bench_planned_at(2).index, 16);
    CHECK_EQ_U64(test, bench_planned_at(2).row_count, 1);
    CHECK_EQ_I64(test, bench_planned_at(2).month_day, november());
    approved = bench_approved_at(3);
    CHECK_EQ_U64(test, approved.shifts, 17);
    CHECK_EQ_U64(test, approved.person, BENCH_DECIDER);
    CHECK_EQ_U64(test, approved.hash, bench_hash(rows, 17));
    CHECK_EQ_U64(test, approved.late, 0);
    answered = contracts_bench_answered(4);
    CHECK_EQ_U64(test, answered.outcome, STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.shifts, 17);
    CHECK_EQ_I64(test, answered.month_day, november());
    CHECK_EQ_U64(test, answered.call.ticket.tool, STAFF_TOOL_APPROVE_SCHEDULE);
}

static void t_an_approval_moves_the_staged_rows_and_empties_the_staging(ctest_t *test) {
    const staff_schedule_row *held[ROWS];
    contracts_rows_page page = {.rows = held, .skip = 1, .cap = ROWS};
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 3);
    CHECK_EQ_U64(test, approve(november(), 3), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
    CHECK_EQ_I64(test, contracts_bench_book()->staging_month, 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, 3);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 1);
    CHECK_EQ_U64(test, contracts_approval_of(contracts_bench_book(), november())->shifts, 3);
    CHECK_EQ_U64(test, contracts_approval_of(contracts_bench_book(), november())->late, 0);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), november(), &page), 2);
    CHECK_EQ_MEM(test, held[0], sizeof rows[1], &rows[1], sizeof rows[1]);
    CHECK_EQ_MEM(test, held[1], sizeof rows[2], &rows[2], sizeof rows[2]);
}

static void t_an_approval_that_does_not_match_the_staged_rows_is_staging(ctest_t *test) {
    bench_approval approval;
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 3);
    approval = bench_approval_of(november(), rows, 3);
    approval.decided_s = before_month(november());
    approval.request.late = 0;
    approval.request.shifts = 2;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_STAGING);
    approval.request.shifts = 3;
    approval.request.hash ^= 1u;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_STAGING);
    approval.request.hash ^= 1u;
    approval.request.row_count = 0;
    approval.request.shifts = 0;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_STAGING);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, 0);
    CHECK_EQ_U64(test, approve(november(), 3), BENCH_ACCEPTED);
}

static void t_a_gap_or_a_row_out_of_order_is_staging(ctest_t *test) {
    staff_schedule_row swapped[3];
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 3);
    swapped[0] = rows[1];
    swapped[1] = rows[0];
    swapped[2] = rows[2];
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), swapped, 3, before_month(november())),
                 STAFF_CONTRACT_REASON_STAGING);
    swapped[1] = rows[1];
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), swapped, 3, before_month(november())),
                 STAFF_CONTRACT_REASON_STAGING);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 2);
}

static void t_rows_outside_their_limits_are_refused(ctest_t *test) {
    staff_schedule_row row[2];
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 2);
    row[0] = rows[0];
    row[0].end_utc = row[0].start_utc;
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), row, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_BAD_FIELD);
    row[0] = rows[0];
    row[0].end_utc += BENCH_DAY;
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), row, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_BAD_FIELD);
    row[0] = rows[0];
    row[0].position = 0;
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), row, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_BAD_FIELD);
    row[0] = rows[0];
    row[0].reserved_tail = 1;
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), row, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_BAD_FIELD);
    row[0] = rows[0];
    row[0].person = 99;
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), row, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_UNKNOWN);
    CHECK_EQ_U64(test, bench_stage_and_approve(november() + 1, rows, 1, before_month(november())),
                 STAFF_CONTRACT_REASON_BAD_DATE);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
}

static void t_an_approval_outside_its_limits_is_refused(ctest_t *test) {
    bench_approval approval;
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 1);
    approval = bench_approval_of(november(), rows, 1);
    approval.decided_s = before_month(november());
    approval.request.late = 0;
    approval.request.call.ticket.person = 0;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
    approval.request.call.ticket.person = BENCH_DECIDER;
    approval.decided_s = 0;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
    approval.decided_s = before_month(november());
    approval.request.late = 1;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
    approval.request.late = 0;
    approval.request.reserved = 1;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
    approval.request.reserved = 0;
    approval.request.month_day = november() + 3;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_DATE);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, 0);
}

static void t_an_approval_on_the_first_day_of_the_month_is_late(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 1);
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-11-01", 0, 30)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_approval_of(contracts_bench_book(), november())->late, 1);
    CHECK_EQ_U64(test, bench_approved_at(1).late, 1);
    CHECK_EQ_U64(test, contracts_bench_answered(2).late, 1);
}

static void t_a_re_approval_replaces_only_that_months_rows(ctest_t *test) {
    const staff_schedule_row *held[ROWS];
    contracts_rows_page page = {.rows = held, .skip = 0, .cap = ROWS};
    CHECK(test, bench_scene());
    make_rows("2026-12-04", 2);
    CHECK_EQ_U64(test, approve(december(), 2), BENCH_ACCEPTED);
    make_rows("2026-11-06", 3);
    CHECK_EQ_U64(test, approve(november(), 3), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, contracts_bench_book()->approval[0].month_day, november());
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, 5);
    make_rows("2026-11-13", 1);
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, before_month(november()) + BENCH_HOUR),
                 BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, 2);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 3);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, 3);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), november(), &page), 1);
    CHECK_EQ_MEM(test, held[0], sizeof rows[0], &rows[0], sizeof rows[0]);
    CHECK_EQ_U64(test, contracts_approved_rows(contracts_bench_book(), december(), &page), 2);
    CHECK_EQ_I64(test, held[0]->start_utc, bench_at("2026-12-04", 22, 0));
    CHECK_EQ_U64(test, contracts_bench_book()->row[3].person, 0);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    bench_approval approval;
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 1);
    approval = bench_approval_of(november(), rows, 1);
    approval.request.late = 0;
    approval.time_unknown = true;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_bench_reason(), STAFF_CONTRACT_REASON_BAD_FIELD);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 1);
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, before_month(november()) + BENCH_DAY),
                 BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, before_month(november())), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_answered(contracts_bench_count() - 1u).outcome, STAFF_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, 1);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 2);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-28"));
}

static void t_the_approver_is_the_person_of_the_call(ctest_t *test) {
    bench_approval approval;
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 1);
    approval = bench_approval_of(november(), rows, 1);
    approval.decided_s = before_month(november());
    approval.request.late = 0;
    approval.request.call.ticket.person = BENCH_EVA;
    CHECK_EQ_I64(test, bench_send_approve(&approval), EVTEST_OK);
    CHECK_EQ_U64(test, contracts_approval_of(contracts_bench_book(), november())->person, BENCH_EVA);
    CHECK_EQ_U64(test, contracts_bench_answered(contracts_bench_count() - 1u).person, BENCH_EVA);
}

static void t_a_refused_approval_emits_a_rejection_then_the_answer(ctest_t *test) {
    CHECK(test, bench_scene());
    make_rows("2026-11-06", 2);
    rows[1] = rows[0];
    CHECK_EQ_U64(test, approve(november(), 2), STAFF_CONTRACT_REASON_STAGING);
    CHECK_EQ_U64(test, contracts_bench_count(), 2);
    CHECK_EQ_U64(test, contracts_bench_kind(0), STAFF_CONTRACTS_REJECTED);
    CHECK_EQ_U64(test, contracts_bench_refusal(0).command, STAFF_CONTRACT_COMMAND_APPROVE);
    CHECK_EQ_U64(test, contracts_bench_refusal(0).subject, (uint32_t)november());
    CHECK_EQ_U64(test, contracts_bench_refusal(0).person, BENCH_DECIDER);
    CHECK_EQ_U64(test, contracts_bench_answered(1).outcome, STAFF_OUTCOME_REFUSED);
}

CTEST_SUITE("contracts_approve",
    {"approve_emits_planned_rows_then_approved", t_approve_emits_planned_rows_then_approved},
    {"an_approval_moves_the_staged_rows_and_empties_the_staging",
     t_an_approval_moves_the_staged_rows_and_empties_the_staging},
    {"an_approval_that_does_not_match_the_staged_rows_is_staging",
     t_an_approval_that_does_not_match_the_staged_rows_is_staging},
    {"a_gap_or_a_row_out_of_order_is_staging", t_a_gap_or_a_row_out_of_order_is_staging},
    {"rows_outside_their_limits_are_refused", t_rows_outside_their_limits_are_refused},
    {"an_approval_outside_its_limits_is_refused", t_an_approval_outside_its_limits_is_refused},
    {"an_approval_on_the_first_day_of_the_month_is_late", t_an_approval_on_the_first_day_of_the_month_is_late},
    {"a_re_approval_replaces_only_that_months_rows", t_a_re_approval_replaces_only_that_months_rows},
    {"a_step_of_unknown_time_decides_nothing_that_needs_it", t_a_step_of_unknown_time_decides_nothing_that_needs_it},
    {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
    {"the_approver_is_the_person_of_the_call", t_the_approver_is_the_person_of_the_call},
    {"a_refused_approval_emits_a_rejection_then_the_answer", t_a_refused_approval_emits_a_rejection_then_the_answer})
