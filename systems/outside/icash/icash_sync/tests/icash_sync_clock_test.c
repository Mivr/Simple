#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { STALL_S = 5000, FAR_S = 100000 };

static icash_sync_sync image;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool start(uint16_t operation) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = BENCH_CHANGE;
    return bench_in_flight(operation, &arg);
}

static uint32_t outputs_of_tick(int64_t now_s, uint32_t missed) {
    icash_sync_bench_at(now_s);
    if (bench_tick_deliver(missed) != EVTEST_OK) return UINT32_MAX;
    return icash_sync_bench_outputs();
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    bool quiet = true;
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS));
    for (int64_t back = 0; back <= ICASH_SYNC_GIVE_UP_S - 1; back++) {
        icash_sync_bench_at(BENCH_EVENING - back * 100);
        quiet = bench_tick_deliver(0) == EVTEST_OK && icash_sync_bench_outputs() == 0 && quiet;
        quiet = icash_sync_bench_tick(0) && quiet;
    }
    CHECK(test, quiet);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CALL], 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING - 7000, 0), 1);
    CHECK_EQ_U64(test, icash_sync_bench_output_kind(0), ICASH_ENDED);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + FAR_S, 0), 0);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CALL], ICASH_SYNC_GIVE_UP_S - 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2 * FAR_S, ICASH_SYNC_GIVE_UP_S - 3u), 0);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2 * FAR_S, ICASH_SYNC_GIVE_UP_S - 2u), 1);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS) && icash_sync_bench_tick(0));
    image = *state();
    for (uint32_t count = 1; count < ICASH_SYNC_COUNTS; count++) image.left_s[count] = ICASH_SYNC_RETRY_CAP_S;
    CHECK(test, bench_preset(&image));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + STALL_S, STALL_S), 1);
    CHECK_EQ_U64(test, icash_sync_bench_output_kind(0), ICASH_ENDED);
    CHECK(test, icash_sync_bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
    for (uint32_t count = ICASH_SYNC_COUNT_CONFIG; count < ICASH_SYNC_COUNTS; count++) {
        CHECK_EQ_U64(test, state()->left_s[count], 0);
    }
}

static void t_a_count_set_outside_a_tick_starts_at_the_next_tick(ctest_t *test) {
    CHECK(test, bench_reset() && start(ICASH_OP_ITEMS));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 1, STALL_S), 0);
    CHECK(test, icash_sync_bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_CALL], ICASH_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, icash_sync_left_after(state(), ICASH_SYNC_COUNT_CALL, 1), ICASH_SYNC_GIVE_UP_S - 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2, ICASH_SYNC_GIVE_UP_S - 1u), 1);
    CHECK_EQ_U64(test, icash_sync_left_after(NULL, ICASH_SYNC_COUNT_CALL, 1), 0);
    CHECK_EQ_U64(test, icash_sync_left_after(state(), ICASH_SYNC_COUNTS, 1), 0);
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_COMPLETED, &arg) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_EVENING - ICASH_SYNC_COMPLETE_LAG_S);
    arg.now_utc = BENCH_NOON;
    done.newest_utc = BENCH_NOON;
    icash_sync_bench_at(BENCH_NOON);
    CHECK(test, bench_in_flight(ICASH_OP_COMPLETED, &arg) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_EVENING - ICASH_SYNC_COMPLETE_LAG_S);
    CHECK_EQ_I64(test, state()->newest_utc, BENCH_NOON);
    CHECK_EQ_I64(test, state()->last_ok_utc, BENCH_NOON);
    CHECK(test, !icash_sync_running(state(), icash_sync_bench_venue(), BENCH_NOON + ICASH_SYNC_ACTIVE_S));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    CHECK(test, bench_reset());
    CHECK_EQ_U64(test, outputs_of_tick(0, 0), 0);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, state()->call, 0);
    CHECK(test, start(ICASH_OP_ITEMS));
    CHECK(test, bench_finish(&done, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_I64(test, state()->last_failure_utc, 0);
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    const uint32_t ids[] = {801, 802, 803};
    static icash_sync_sync folded;
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, ids, 3, 0) && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    for (uint32_t second = 0; second < 6; second++) {
        icash_sync_bench_at(BENCH_EVENING + second);
        CHECK(test, icash_sync_bench_tick(0));
        CHECK_EQ_I64(test, icash_sync_bench_answer(OUTCALL_OUTCOME_OK, NULL), EVTEST_OK);
    }
    folded = *state();
    CHECK(test, folded.call >= 6);
    CHECK_EQ_I64(test, evtest_kit_refold(icash_sync_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof folded, &folded, sizeof folded);
}

CTEST_SUITE("icash_sync_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_count_set_outside_a_tick_starts_at_the_next_tick", t_a_count_set_outside_a_tick_starts_at_the_next_tick},
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state})
