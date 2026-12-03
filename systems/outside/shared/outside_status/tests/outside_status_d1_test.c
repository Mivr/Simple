#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 4, END_S = BENCH_NOW_S + 20, EARLIER_S = BENCH_NOW_S - 60 };

static const outside_status_adapter *run(const outside_status_bench_result *end) {
    if (!outside_status_bench_reset()) return NULL;
    if (!outside_status_bench_start(OUTSIDE_STATUS_D1, end->call, EARLIER_S)) return NULL;
    if (!outside_status_bench_end(OUTSIDE_STATUS_D1, end)) return NULL;
    return outside_status_bench_adapter(OUTSIDE_STATUS_D1);
}

static outside_status_bench_result ended(uint16_t operation, uint8_t outcome, uint8_t verdict) {
    outside_status_bench_result end = outside_status_bench_done(CALL, outcome, END_S);
    end.operation = operation;
    end.answer = verdict;
    return end;
}

static void check_state(ctest_t *test, const outside_status_bench_result *end, bool succeeded, bool failed) {
    const outside_status_adapter *found = run(end);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_I64(test, found->last_ok_s, succeeded ? END_S : 0);
    CHECK_EQ_I64(test, found->last_failure_s, failed ? END_S : 0);
    CHECK_EQ_U64(test, found->call, 0);
}

static void t_d1_a_read_with_rows_is_an_ok(ctest_t *test) {
    for (uint16_t operation = D1_OP_RESV_CHANGED; operation <= D1_OP_SERIES; operation++) {
        outside_status_bench_result end = ended(operation, OUTCALL_OUTCOME_OK, D1_DONE_ROWS);
        check_state(test, &end, true, false);
    }
}

static void t_d1_a_read_refused_empty_is_an_ok_and_a_bad_answer(ctest_t *test) {
    outside_status_bench_result end = ended(D1_OP_EVENTS, OUTCALL_OUTCOME_OK, D1_DONE_EMPTY_REFUSED);
    check_state(test, &end, true, true);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_d1_a_read_with_another_verdict_is_an_ok_and_a_bad_answer(ctest_t *test) {
    outside_status_bench_result end = ended(D1_OP_RESV_ALL, OUTCALL_OUTCOME_OK, D1_DONE_UNSURE);
    check_state(test, &end, true, true);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_d1_a_push_or_check_with_a_known_verdict_changes_neither_time(ctest_t *test) {
    outside_status_bench_result applied = ended(D1_OP_PUSH, OUTCALL_OUTCOME_OK, D1_DONE_APPLIED);
    outside_status_bench_result failed = ended(D1_OP_CHECK, OUTCALL_OUTCOME_OK, D1_DONE_FAILED);
    outside_status_bench_result unsure = ended(D1_OP_PUSH, OUTCALL_OUTCOME_OK, D1_DONE_UNSURE);
    outside_status_bench_result waiting = ended(D1_OP_CHECK, OUTCALL_OUTCOME_OK, D1_DONE_NOT_APPLIED);
    check_state(test, &applied, false, false);
    check_state(test, &failed, false, false);
    check_state(test, &unsure, false, false);
    check_state(test, &waiting, false, false);
}

static void t_d1_a_push_or_check_with_the_other_kind_of_verdict_is_a_bad_answer(ctest_t *test) {
    outside_status_bench_result push = ended(D1_OP_PUSH, OUTCALL_OUTCOME_OK, D1_DONE_NOT_APPLIED);
    outside_status_bench_result check = ended(D1_OP_CHECK, OUTCALL_OUTCOME_OK, D1_DONE_UNSURE);
    outside_status_bench_result none = ended(D1_OP_CHECK, OUTCALL_OUTCOME_OK, D1_DONE_NONE);
    check_state(test, &push, false, true);
    check_state(test, &check, false, true);
    check_state(test, &none, false, true);
}

static void t_d1_an_operation_outside_the_seven_is_a_bad_answer(ctest_t *test) {
    outside_status_bench_result zero = ended(0, OUTCALL_OUTCOME_OK, D1_DONE_ROWS);
    outside_status_bench_result high = ended(UINT16_MAX, OUTCALL_OUTCOME_OK, D1_DONE_ROWS);
    outside_status_bench_result settled = ended(0, OUTCALL_OUTCOME_OK, D1_DONE_APPLIED);
    check_state(test, &zero, false, true);
    check_state(test, &high, false, true);
    check_state(test, &settled, false, true);
}

static void t_d1_a_read_refused_before_sending_is_not_configured(ctest_t *test) {
    outside_status_bench_result end = ended(D1_OP_EVENTS, OUTCALL_OUTCOME_REFUSED, 0);
    check_state(test, &end, false, true);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
}

static void t_d1_a_push_refused_before_sending_changes_neither_time(ctest_t *test) {
    outside_status_bench_result push = ended(D1_OP_PUSH, OUTCALL_OUTCOME_REFUSED, 0);
    outside_status_bench_result check = ended(D1_OP_CHECK, OUTCALL_OUTCOME_REFUSED, 0);
    check_state(test, &push, false, false);
    check_state(test, &check, false, false);
}

static void t_d1_a_refusal_by_the_service_is_a_refused_failure(ctest_t *test) {
    outside_status_bench_result end = ended(D1_OP_PUSH, OUTCALL_OUTCOME_REFUSED, 0);
    end.http_status = 403;
    check_state(test, &end, false, true);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_d1_not_configured_is_a_failure_for_a_push_too(ctest_t *test) {
    outside_status_bench_result end = ended(D1_OP_PUSH, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    check_state(test, &end, false, true);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
}

static void t_d1_every_other_failed_outcome_is_kept_as_it_is(ctest_t *test) {
    for (uint8_t outcome = OUTCALL_OUTCOME_UNREACHABLE; outcome <= OUTCALL_OUTCOME_LOST; outcome++) {
        outside_status_bench_result end = ended(D1_OP_PUSH, outcome, 0);
        if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) continue;
        check_state(test, &end, false, true);
        CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->last_outcome, outcome);
    }
}

static void t_d1_skipped_records_come_from_the_pages_that_hold_rows(ctest_t *test) {
    outside_status_bench_result page = ended(D1_OP_EVENTS, OUTCALL_OUTCOME_OK, D1_DONE_ROWS);
    outside_status_bench_result missing = ended(D1_OP_RESV_MISSING, OUTCALL_OUTCOME_OK, D1_DONE_ROWS);
    page.skipped = 6;
    missing.skipped = 90;
    check_state(test, &page, true, false);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->skipped, 6);
    check_state(test, &missing, true, false);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_D1)->skipped, 0);
}

CTEST_SUITE("outside_status_d1",
    {"d1_a_read_with_rows_is_an_ok", t_d1_a_read_with_rows_is_an_ok},
    {"d1_a_read_refused_empty_is_an_ok_and_a_bad_answer", t_d1_a_read_refused_empty_is_an_ok_and_a_bad_answer},
    {"d1_a_read_with_another_verdict_is_an_ok_and_a_bad_answer", t_d1_a_read_with_another_verdict_is_an_ok_and_a_bad_answer},
    {"d1_a_push_or_check_with_a_known_verdict_changes_neither_time",
     t_d1_a_push_or_check_with_a_known_verdict_changes_neither_time},
    {"d1_a_push_or_check_with_the_other_verdict_is_a_bad_answer",
     t_d1_a_push_or_check_with_the_other_kind_of_verdict_is_a_bad_answer},
    {"d1_an_operation_outside_the_seven_is_a_bad_answer", t_d1_an_operation_outside_the_seven_is_a_bad_answer},
    {"d1_a_read_refused_before_sending_is_not_configured", t_d1_a_read_refused_before_sending_is_not_configured},
    {"d1_a_push_refused_before_sending_changes_neither_time", t_d1_a_push_refused_before_sending_changes_neither_time},
    {"d1_a_refusal_by_the_service_is_a_refused_failure", t_d1_a_refusal_by_the_service_is_a_refused_failure},
    {"d1_not_configured_is_a_failure_for_a_push_too", t_d1_not_configured_is_a_failure_for_a_push_too},
    {"d1_every_other_failed_outcome_is_kept_as_it_is", t_d1_every_other_failed_outcome_is_kept_as_it_is},
    {"d1_skipped_records_come_from_the_pages_that_hold_rows", t_d1_skipped_records_come_from_the_pages_that_hold_rows})
