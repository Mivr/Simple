#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 7, START_S = BENCH_NOW_S, END_S = BENCH_NOW_S + 12 };

static void check_open(ctest_t *test, unsigned adapter) {
    const outside_status_adapter *found;
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(adapter, CALL, START_S));
    found = outside_status_bench_adapter(adapter);
    CHECK_EQ_U64(test, found->call, CALL);
    CHECK_EQ_I64(test, found->started_s, START_S);
    CHECK_EQ_I64(test, found->last_ok_s, 0);
    CHECK_EQ_I64(test, found->last_failure_s, 0);
}

static void check_success(ctest_t *test, unsigned adapter) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_OK, END_S);
    const outside_status_adapter *found;
    end.operation = adapter == OUTSIDE_STATUS_D1 ? D1_OP_EVENTS : 1;
    end.answer = adapter == OUTSIDE_STATUS_D1 ? D1_DONE_ROWS : 1;
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(adapter, CALL, START_S));
    CHECK(test, outside_status_bench_end(adapter, &end));
    found = outside_status_bench_adapter(adapter);
    CHECK_EQ_U64(test, found->call, 0);
    CHECK_EQ_I64(test, found->last_ok_s, END_S);
    CHECK_EQ_I64(test, found->last_failure_s, 0);
}

static void check_failure(ctest_t *test, unsigned adapter) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_TIMEOUT, END_S);
    const outside_status_adapter *found;
    end.operation = adapter == OUTSIDE_STATUS_D1 ? D1_OP_EVENTS : 1;
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(adapter, CALL, START_S));
    CHECK(test, outside_status_bench_end(adapter, &end));
    found = outside_status_bench_adapter(adapter);
    CHECK_EQ_U64(test, found->call, 0);
    CHECK_EQ_I64(test, found->last_failure_s, END_S);
    CHECK_EQ_U64(test, found->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_I64(test, found->last_ok_s, 0);
}

static void t_icash_started_opens_the_call(ctest_t *test) {
    check_open(test, OUTSIDE_STATUS_ICASH);
}

static void t_icash_ended_sets_the_last_ok_and_closes_the_call(ctest_t *test) {
    check_success(test, OUTSIDE_STATUS_ICASH);
}

static void t_icash_ended_with_a_failed_outcome_sets_the_last_failure(ctest_t *test) {
    check_failure(test, OUTSIDE_STATUS_ICASH);
}

static void t_d1_started_opens_the_call(ctest_t *test) {
    check_open(test, OUTSIDE_STATUS_D1);
}

static void t_d1_ended_sets_the_last_ok_and_closes_the_call(ctest_t *test) {
    check_success(test, OUTSIDE_STATUS_D1);
}

static void t_d1_ended_with_a_failed_outcome_sets_the_last_failure(ctest_t *test) {
    check_failure(test, OUTSIDE_STATUS_D1);
}

static void t_viva_started_opens_the_call(ctest_t *test) {
    check_open(test, OUTSIDE_STATUS_VIVA);
}

static void t_viva_ended_sets_the_last_ok_and_closes_the_call(ctest_t *test) {
    check_success(test, OUTSIDE_STATUS_VIVA);
}

static void t_viva_ended_with_a_failed_outcome_sets_the_last_failure(ctest_t *test) {
    check_failure(test, OUTSIDE_STATUS_VIVA);
}

static void t_signin_fetch_status_started_opens_the_fetch(ctest_t *test) {
    check_open(test, OUTSIDE_STATUS_ACCESS);
}

static void t_signin_fetch_status_ended_sets_the_last_ok_and_closes_the_fetch(ctest_t *test) {
    check_success(test, OUTSIDE_STATUS_ACCESS);
}

static void t_signin_fetch_ended_with_a_failed_outcome_sets_the_last_failure(ctest_t *test) {
    check_failure(test, OUTSIDE_STATUS_ACCESS);
}

static void t_the_four_adapters_keep_their_own_status(ctest_t *test) {
    outside_status_line line;
    CHECK(test, outside_status_bench_reset());
    for (unsigned adapter = 0; adapter < OUTSIDE_STATUS_ADAPTERS; adapter++) {
        CHECK(test, outside_status_bench_start(adapter, CALL + adapter, START_S));
    }
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_VIVA, &line));
    CHECK_EQ_U64(test, line.in_flight, 1);
    for (unsigned adapter = 0; adapter < OUTSIDE_STATUS_ADAPTERS; adapter++) {
        CHECK_EQ_U64(test, outside_status_bench_adapter(adapter)->call, CALL + adapter);
    }
}

CTEST_SUITE("outside_status_entry",
    {"icash_started_opens_the_call", t_icash_started_opens_the_call},
    {"icash_ended_sets_the_last_ok_and_closes_the_call", t_icash_ended_sets_the_last_ok_and_closes_the_call},
    {"icash_ended_with_a_failed_outcome_sets_the_last_failure", t_icash_ended_with_a_failed_outcome_sets_the_last_failure},
    {"d1_started_opens_the_call", t_d1_started_opens_the_call},
    {"d1_ended_sets_the_last_ok_and_closes_the_call", t_d1_ended_sets_the_last_ok_and_closes_the_call},
    {"d1_ended_with_a_failed_outcome_sets_the_last_failure", t_d1_ended_with_a_failed_outcome_sets_the_last_failure},
    {"viva_started_opens_the_call", t_viva_started_opens_the_call},
    {"viva_ended_sets_the_last_ok_and_closes_the_call", t_viva_ended_sets_the_last_ok_and_closes_the_call},
    {"viva_ended_with_a_failed_outcome_sets_the_last_failure", t_viva_ended_with_a_failed_outcome_sets_the_last_failure},
    {"signin_fetch_status_started_opens_the_fetch", t_signin_fetch_status_started_opens_the_fetch},
    {"signin_fetch_status_ended_sets_the_last_ok_and_closes_the_fetch",
     t_signin_fetch_status_ended_sets_the_last_ok_and_closes_the_fetch},
    {"signin_fetch_ended_with_a_failed_outcome_sets_the_last_failure",
     t_signin_fetch_ended_with_a_failed_outcome_sets_the_last_failure},
    {"the_four_adapters_keep_their_own_status", t_the_four_adapters_keep_their_own_status})
