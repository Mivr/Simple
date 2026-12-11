#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 3, END_S = BENCH_NOW_S + 30, EARLIER_S = BENCH_NOW_S - 60, HTTP_FORBIDDEN = 403 };

static const outside_status_adapter *run(unsigned adapter, const outside_status_bench_result *end) {
    if (!outside_status_bench_reset()) return NULL;
    if (!outside_status_bench_start(adapter, end->call, EARLIER_S)) return NULL;
    if (!outside_status_bench_end(adapter, end)) return NULL;
    return outside_status_bench_adapter(adapter);
}

static void check_failed(ctest_t *test, unsigned adapter, const outside_status_bench_result *end, uint8_t outcome) {
    const outside_status_adapter *found = run(adapter, end);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_I64(test, found->last_failure_s, END_S);
    CHECK_EQ_U64(test, found->last_outcome, outcome);
    CHECK_EQ_U64(test, found->call, 0);
}

static void check_ok(ctest_t *test, unsigned adapter, const outside_status_bench_result *end) {
    const outside_status_adapter *found = run(adapter, end);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_I64(test, found->last_ok_s, END_S);
    CHECK_EQ_I64(test, found->last_failure_s, 0);
}

static void check_quiet(ctest_t *test, unsigned adapter, const outside_status_bench_result *end) {
    const outside_status_adapter *found = run(adapter, end);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_I64(test, found->last_ok_s, 0);
    CHECK_EQ_I64(test, found->last_failure_s, 0);
    CHECK_EQ_U64(test, found->call, 0);
}

static void t_icash_not_configured_note_is_a_failure_of_that_outcome(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.note = ICASH_NOTE_NOT_CONFIGURED;
    check_failed(test, OUTSIDE_STATUS_ICASH, &end, OUTCALL_OUTCOME_NOT_CONFIGURED);
}

static void t_icash_stale_note_changes_neither_time(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.note = ICASH_NOTE_STALE;
    check_quiet(test, OUTSIDE_STATUS_ICASH, &end);
}

static void t_icash_login_and_lost_session_and_sort_answers_change_neither_time(ctest_t *test) {
    const uint8_t answers[] = {ICASH_ANSWER_LOGGED_IN, ICASH_ANSWER_SESSION_LOST, ICASH_ANSWER_SORT_REFUSED};
    for (unsigned index = 0; index < sizeof answers; index++) {
        outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
        end.answer = answers[index];
        check_quiet(test, OUTSIDE_STATUS_ICASH, &end);
    }
}

static void t_icash_refused_change_is_a_refused_failure(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.answer = ICASH_ANSWER_CHANGE_REFUSED;
    check_failed(test, OUTSIDE_STATUS_ICASH, &end, OUTCALL_OUTCOME_REFUSED);
}

static void t_icash_outcome_ok_counts_the_skipped_records(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    const outside_status_adapter *found;
    end.skipped = 5;
    check_ok(test, OUTSIDE_STATUS_ICASH, &end);
    found = outside_status_bench_adapter(OUTSIDE_STATUS_ICASH);
    CHECK_EQ_U64(test, found->skipped, 5);
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL + 1, END_S));
    end.call = CALL + 1;
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end));
    CHECK_EQ_U64(test, found->skipped, 10);
}

static void t_icash_every_failed_outcome_is_kept_as_it_is(ctest_t *test) {
    for (uint8_t outcome = OUTCALL_OUTCOME_REFUSED; outcome <= OUTCALL_OUTCOME_LOST; outcome++) {
        outside_status_bench_result end = outside_status_bench_done(CALL, outcome, END_S);
        check_failed(test, OUTSIDE_STATUS_ICASH, &end, outcome);
    }
}

static void t_viva_not_configured_note_is_a_failure_of_that_outcome(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.note = VIVA_NOTE_NOT_CONFIGURED;
    check_failed(test, OUTSIDE_STATUS_VIVA, &end, OUTCALL_OUTCOME_NOT_CONFIGURED);
}

static void t_viva_account_off_note_and_token_answer_change_neither_time(ctest_t *test) {
    outside_status_bench_result off = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    outside_status_bench_result token = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    off.note = VIVA_NOTE_ACCOUNT_OFF;
    token.answer = VIVA_ANSWER_TOKEN;
    check_quiet(test, OUTSIDE_STATUS_VIVA, &off);
    check_quiet(test, OUTSIDE_STATUS_VIVA, &token);
}

static void t_viva_a_search_refused_for_its_missing_token_changes_neither_time(ctest_t *test) {
    outside_status_bench_result missing = outside_status_bench_done(CALL, OUTCALL_OUTCOME_REFUSED, END_S);
    outside_status_bench_result unset = outside_status_bench_done(CALL, OUTCALL_OUTCOME_NOT_CONFIGURED, END_S);
    outside_status_bench_result refused = outside_status_bench_done(CALL, OUTCALL_OUTCOME_REFUSED, END_S);
    missing.operation = VIVA_OP_ACCOUNT_TXNS;
    unset.operation = VIVA_OP_ACCOUNT_TXNS;
    refused.operation = VIVA_OP_ACCOUNT_TXNS;
    refused.http_status = HTTP_FORBIDDEN;
    check_quiet(test, OUTSIDE_STATUS_VIVA, &missing);
    check_quiet(test, OUTSIDE_STATUS_VIVA, &unset);
    check_failed(test, OUTSIDE_STATUS_VIVA, &refused, OUTCALL_OUTCOME_REFUSED);
}

static void t_viva_outcome_ok_counts_the_skipped_records(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.skipped = 9;
    check_ok(test, OUTSIDE_STATUS_VIVA, &end);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->skipped, 9);
}

static void t_viva_a_failed_token_call_is_a_failure(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_UNAUTHORIZED, END_S);
    end.operation = VIVA_OP_TOKEN;
    check_failed(test, OUTSIDE_STATUS_VIVA, &end, OUTCALL_OUTCOME_UNAUTHORIZED);
}

static void t_signin_an_ok_fetch_counts_no_skipped_records(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    end.skipped = 4;
    check_ok(test, OUTSIDE_STATUS_ACCESS, &end);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ACCESS)->skipped, 0);
}

CTEST_SUITE("outside_status_judge",
    {"icash_not_configured_note_is_a_failure_of_that_outcome", t_icash_not_configured_note_is_a_failure_of_that_outcome},
    {"icash_stale_note_changes_neither_time", t_icash_stale_note_changes_neither_time},
    {"icash_login_lost_session_and_sort_answers_change_neither_time",
     t_icash_login_and_lost_session_and_sort_answers_change_neither_time},
    {"icash_refused_change_is_a_refused_failure", t_icash_refused_change_is_a_refused_failure},
    {"icash_outcome_ok_counts_the_skipped_records", t_icash_outcome_ok_counts_the_skipped_records},
    {"icash_every_failed_outcome_is_kept_as_it_is", t_icash_every_failed_outcome_is_kept_as_it_is},
    {"viva_not_configured_note_is_a_failure_of_that_outcome", t_viva_not_configured_note_is_a_failure_of_that_outcome},
    {"viva_account_off_note_and_token_answer_change_neither_time",
     t_viva_account_off_note_and_token_answer_change_neither_time},
    {"viva_a_search_refused_for_its_missing_token_changes_neither_time",
     t_viva_a_search_refused_for_its_missing_token_changes_neither_time},
    {"viva_outcome_ok_counts_the_skipped_records", t_viva_outcome_ok_counts_the_skipped_records},
    {"viva_a_failed_token_call_is_a_failure", t_viva_a_failed_token_call_is_a_failure},
    {"signin_an_ok_fetch_counts_no_skipped_records", t_signin_an_ok_fetch_counts_no_skipped_records})
