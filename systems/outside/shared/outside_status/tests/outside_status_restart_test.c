#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 9, START_S = BENCH_NOW_S, END_S = BENCH_NOW_S + 5, RESTART_S = BENCH_NOW_S + 100 };

static void finish_one(unsigned adapter, uint32_t call, uint8_t outcome) {
    outside_status_bench_result end = outside_status_bench_done(call, outcome, END_S);
    end.operation = adapter == OUTSIDE_STATUS_D1 ? D1_OP_EVENTS : 1;
    end.answer = adapter == OUTSIDE_STATUS_D1 ? D1_DONE_ROWS : 1;
    (void)outside_status_bench_start(adapter, call, START_S);
    (void)outside_status_bench_end(adapter, &end);
}

static void t_starts_empty_after_rt_started(ctest_t *test) {
    outside_status_status empty;
    memset(&empty, 0, sizeof empty);
    CHECK(test, outside_status_bench_reset());
    for (unsigned adapter = 0; adapter < OUTSIDE_STATUS_ADAPTERS; adapter++) {
        finish_one(adapter, CALL, OUTCALL_OUTCOME_OK);
        finish_one(adapter, CALL + 1, OUTCALL_OUTCOME_TIMEOUT);
    }
    CHECK(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_ok_s != 0);
    CHECK(test, outside_status_bench_restart(RESTART_S));
    CHECK_EQ_MEM(test, outside_status_bench_state(), sizeof empty, &empty, sizeof empty);
}

static void t_a_call_open_at_a_restart_stays_open(ctest_t *test) {
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_VIVA, CALL, START_S));
    finish_one(OUTSIDE_STATUS_ICASH, CALL, OUTCALL_OUTCOME_OK);
    CHECK(test, outside_status_bench_restart(RESTART_S));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->call, CALL);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_VIVA)->started_s, START_S);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_ok_s, 0);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, 0);
}

static void t_a_call_kept_at_a_restart_ends_as_before(ctest_t *test) {
    outside_status_bench_result end = outside_status_bench_done(CALL, OUTCALL_OUTCOME_UNKNOWN, RESTART_S);
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_ICASH, CALL, START_S));
    CHECK(test, outside_status_bench_restart(RESTART_S));
    CHECK(test, outside_status_bench_end(OUTSIDE_STATUS_ICASH, &end));
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->call, 0);
    CHECK_EQ_I64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_failure_s, RESTART_S);
    CHECK_EQ_U64(test, outside_status_bench_adapter(OUTSIDE_STATUS_ICASH)->last_outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_a_second_rt_started_changes_nothing(ctest_t *test) {
    outside_status_status once;
    CHECK(test, outside_status_bench_reset());
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_D1, CALL, START_S));
    CHECK(test, outside_status_bench_restart(RESTART_S));
    memcpy(&once, outside_status_bench_state(), sizeof once);
    CHECK(test, outside_status_bench_restart(RESTART_S + 1));
    CHECK_EQ_MEM(test, outside_status_bench_state(), sizeof once, &once, sizeof once);
}

static void t_a_restart_of_unknown_time_empties_the_state_too(ctest_t *test) {
    outside_status_status empty;
    ev_started started = {.starts = 1};
    memset(&empty, 0, sizeof empty);
    CHECK(test, outside_status_bench_reset());
    finish_one(OUTSIDE_STATUS_ACCESS, CALL, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, outside_status_bench_fold_at(EV_KIND_STARTED, &started, sizeof started, INT64_MIN), EVTEST_OK);
    CHECK_EQ_MEM(test, outside_status_bench_state(), sizeof empty, &empty, sizeof empty);
}

static void t_a_refold_after_a_restart_gives_the_same_state(ctest_t *test) {
    outside_status_status before;
    CHECK(test, outside_status_bench_reset());
    finish_one(OUTSIDE_STATUS_ICASH, CALL, OUTCALL_OUTCOME_OK);
    CHECK(test, outside_status_bench_restart(RESTART_S));
    finish_one(OUTSIDE_STATUS_D1, CALL + 2, OUTCALL_OUTCOME_OK);
    CHECK(test, outside_status_bench_start(OUTSIDE_STATUS_VIVA, CALL + 3, RESTART_S));
    memcpy(&before, outside_status_bench_state(), sizeof before);
    CHECK_EQ_U64(test, evtest_kit_refold(outside_status_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, outside_status_bench_state(), sizeof before, &before, sizeof before);
}

CTEST_SUITE("outside_status_restart",
    {"starts_empty_after_rt_started", t_starts_empty_after_rt_started},
    {"a_call_open_at_a_restart_stays_open", t_a_call_open_at_a_restart_stays_open},
    {"a_call_kept_at_a_restart_ends_as_before", t_a_call_kept_at_a_restart_ends_as_before},
    {"a_second_rt_started_changes_nothing", t_a_second_rt_started_changes_nothing},
    {"a_restart_of_unknown_time_empties_the_state_too", t_a_restart_of_unknown_time_empties_the_state_too},
    {"a_refold_after_a_restart_gives_the_same_state", t_a_refold_after_a_restart_gives_the_same_state})
