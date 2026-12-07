#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { STALL_S = 5000, FAR_S = 100000, DAY_S = 86400 };

static d1_sync_sync image;

static const d1_sync_sync *state(void) {
    return d1_sync_bench_sync();
}

static bool start(void) {
    d1_arg_page arg = bench_page_arg(0, D1_PAGE_GAPS_OK);
    return bench_open_call(D1_OP_SERIES, &arg);
}

static uint32_t outputs_of_tick(int64_t now_s, uint32_t missed) {
    d1_sync_bench_at(now_s);
    if (d1_sync_bench_tick_deliver(missed) != EVTEST_OK) return UINT32_MAX;
    return d1_sync_bench_outputs();
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    bool quiet = true;
    CHECK(test, d1_sync_bench_reset() && start());
    for (int64_t back = 0; back <= D1_SYNC_GIVE_UP_S - 1; back++) {
        d1_sync_bench_at(BENCH_NOW - back * 100);
        quiet = d1_sync_bench_tick_deliver(0) == EVTEST_OK && d1_sync_bench_outputs() == 0 && quiet;
        quiet = d1_sync_bench_tick(0) && quiet;
    }
    CHECK(test, quiet);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW - 70000, 0), 1);
    CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start() && d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + FAR_S, 0), 0);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], D1_SYNC_GIVE_UP_S - 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + 2 * FAR_S, D1_SYNC_GIVE_UP_S - 3u), 0);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + 2 * FAR_S, D1_SYNC_GIVE_UP_S - 2u), 1);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start() && d1_sync_bench_tick(0));
    image = *state();
    for (uint32_t count = 1; count < D1_SYNC_COUNTS; count++) image.left_s[count] = D1_SYNC_RETRY_MAX_S;
    CHECK(test, d1_sync_bench_preset(&image));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + STALL_S, STALL_S), 1);
    CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
    CHECK(test, d1_sync_bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
    for (uint32_t count = D1_SYNC_COUNT_HOLD; count < D1_SYNC_COUNTS; count++) {
        CHECK_EQ_U64(test, state()->left_s[count], 0);
    }
}

static void t_a_count_set_outside_a_tick_starts_at_the_next_tick(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && start());
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + 1, STALL_S), 0);
    CHECK(test, d1_sync_bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_CALL], D1_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, d1_sync_left_after(state(), D1_SYNC_COUNT_CALL, 1), D1_SYNC_GIVE_UP_S - 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_NOW + 2, D1_SYNC_GIVE_UP_S - 1u), 1);
    CHECK_EQ_U64(test, d1_sync_left_after(NULL, D1_SYNC_COUNT_CALL, 1), 0);
    CHECK_EQ_U64(test, d1_sync_left_after(state(), D1_SYNC_COUNTS, 1), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    d1_done_changed done = bench_changed_done(2, 7000, 4);
    d1_done_changed older = bench_changed_done(2, 6000, 2);
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_tick(0));
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done), EVTEST_OK);
    CHECK_EQ_I64(test, state()->cursor_ms, 7000);
    d1_sync_bench_at(BENCH_NOW - DAY_S);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_chosen().operation, D1_OP_EVENTS);
    CHECK_EQ_U64(test, d1_sync_bench_chosen().call, 2);
    CHECK(test, bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &older));
    CHECK(test, bench_open_call(D1_OP_RESV_CHANGED, NULL) && bench_end(OUTCALL_OUTCOME_OK, HTTP_OK, 0, &older));
    CHECK_EQ_I64(test, state()->cursor_ms, 7000);
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    CHECK_EQ_U64(test, outputs_of_tick(0, 0), 0);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, state()->call, 0);
    CHECK(test, start());
    CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_TIMEOUT, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, state()->operation, D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->left_s[D1_SYNC_COUNT_RETRY], D1_SYNC_RETRY_FIRST_S);
    CHECK(test, start() && d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, outputs_of_tick(0, D1_SYNC_GIVE_UP_S), 1);
    CHECK_EQ_U64(test, d1_sync_bench_output_kind(0), D1_ENDED);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    static d1_sync_sync folded;
    d1_done_page done = bench_page_done(D1_DONE_ROWS, 1, 6);
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_event(BENCH_EVENT_TAG) && d1_sync_bench_mirror(3, BENCH_NOW - 900, 2));
    CHECK(test, d1_sync_bench_run_wanted(SYNC_ADAPTER_D1));
    for (uint32_t second = 0; second < 6; second++) {
        d1_sync_bench_at(BENCH_NOW + second);
        CHECK(test, d1_sync_bench_tick(0));
        CHECK_EQ_I64(test, d1_sync_bench_answer(OUTCALL_OUTCOME_OK, &done), EVTEST_OK);
    }
    folded = *state();
    CHECK_EQ_U64(test, folded.call, 4);
    CHECK_EQ_I64(test, evtest_kit_refold(d1_sync_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(state(), &folded, sizeof folded) == 0);
}

CTEST_SUITE("d1_sync_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_count_set_outside_a_tick_starts_at_the_next_tick", t_a_count_set_outside_a_tick_starts_at_the_next_tick},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
