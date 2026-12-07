#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { NOON = BENCH_NOON, HOUR = BENCH_HOUR, DAY = BENCH_DAY, STALL_S = 5000, FAR_S = 100000, LOG_CAP = 512 };

static viva_sync_sync image;
static scene_call every_second[LOG_CAP];
static uint32_t every_second_count;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static uint32_t outputs_of_tick(int64_t now_s, uint32_t missed) {
    viva_sync_bench_at(now_s);
    if (viva_sync_bench_tick_deliver(missed) != EVTEST_OK) return UINT32_MAX;
    return viva_sync_bench_outputs();
}

static void t_a_wall_clock_set_back_does_not_delay_a_deadline(ctest_t *test) {
    bool quiet = true;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS));
    for (int64_t back = 0; back < VIVA_SYNC_GIVE_UP_S - 1; back++) {
        viva_sync_bench_at(BENCH_EVENING - back * 100);
        quiet = viva_sync_bench_tick_deliver(0) == EVTEST_OK && viva_sync_bench_outputs() == 0 && quiet;
        quiet = bench_tick(0) && quiet;
    }
    CHECK(test, quiet);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CALL], 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING - 7000, 0), 1);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_ENDED);
}

static void t_a_wall_clock_set_forward_does_not_end_one_early(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS) && bench_tick(0));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + FAR_S, 0), 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CALL], VIVA_SYNC_GIVE_UP_S - 2u);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2 * FAR_S, VIVA_SYNC_GIVE_UP_S - 4u), 0);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2 * FAR_S, VIVA_SYNC_GIVE_UP_S - 3u), 1);
}

static void t_a_long_stall_ends_every_deadline_at_the_first_tick(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS) && bench_tick(0));
    image = *state();
    for (uint32_t count = 1; count < VIVA_SYNC_COUNTS; count++) image.left_s[count] = VIVA_SYNC_RETRY_CAP_S;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + STALL_S, STALL_S), 1);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_ENDED);
    CHECK(test, bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->operation, VIVA_OP_NONE);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    for (uint32_t count = VIVA_SYNC_COUNT_CONFIG; count < VIVA_SYNC_COUNTS; count++) {
        CHECK_EQ_U64(test, state()->left_s[count], 0);
    }
}

static void t_a_count_set_outside_a_tick_starts_at_the_next_tick(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS) && viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 1, STALL_S), 0);
    CHECK(test, bench_tick(STALL_S));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, viva_sync_left_after(state(), VIVA_SYNC_COUNT_RETRY, 1), VIVA_SYNC_RETRY_BASE_S - 1);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2, VIVA_SYNC_RETRY_BASE_S - 2u), 0);
    CHECK_EQ_U64(test, outputs_of_tick(BENCH_EVENING + 2, VIVA_SYNC_RETRY_BASE_S - 1u), 2);
    CHECK_EQ_U64(test, viva_sync_left_after(NULL, VIVA_SYNC_COUNT_CALL, 1), 0);
    CHECK_EQ_U64(test, viva_sync_left_after(state(), VIVA_SYNC_COUNTS, 1), 0);
}

static void t_the_failing_age_counts_ticks_not_the_wall_clock(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS) && viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->failing_age_s, 0);
    viva_sync_bench_at(BENCH_EVENING + 3 * DAY);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->failing_age_s, 0);
    viva_sync_bench_at(BENCH_EVENING - DAY);
    CHECK(test, bench_tick(0) && bench_tick(DAY - 3u));
    CHECK_EQ_U64(test, state()->failing_age_s, DAY - 1u);
    CHECK(test, !viva_sync_failing_due(state()));
    CHECK(test, bench_tick(0));
    CHECK(test, viva_sync_failing_due(state()));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_U64(test, outputs_of_tick(0, 0), 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, state()->call, 0);
    CHECK(test, bench_call(VIVA_OP_WALLETS) && viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, state()->night_known, 0);
    CHECK(test, !viva_sync_failing_due(state()));
    CHECK_EQ_U64(test, state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    viva_sync_bench_at(NOON);
    CHECK(test, bench_call(VIVA_OP_WALLETS) && viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_I64(test, state()->failing_night, bench_night(NOON));
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    static viva_sync_sync folded;
    CHECK(test, viva_sync_bench_reset() && bench_mark(NOON - 3 * DAY) && bench_run_wanted(SYNC_ADAPTER_VIVA));
    for (uint32_t second = 0; second < 12; second++) {
        viva_sync_bench_at(BENCH_EVENING + second);
        CHECK(test, bench_tick(0));
        if (bench_chosen().operation != VIVA_OP_NONE) {
            CHECK_EQ_I64(test, bench_answer(OUTCALL_OUTCOME_OK, NULL), EVTEST_OK);
        }
    }
    folded = *state();
    CHECK(test, folded.call >= 4);
    CHECK_EQ_I64(test, evtest_kit_refold(viva_sync_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof folded, &folded, sizeof folded);
}

static void answers(scene_call *call, viva_ended *ended) {
    if (call->operation == VIVA_OP_SALES && call->arg.mark_utc > 0) (void)bench_mark(call->arg.mark_utc);
    if (call->operation == VIVA_OP_SALES && call->arg.from_utc == 0) (void)bench_mark(NOON - 2 * DAY);
    if (call->call % 7 == 3) ended->outcome = OUTCALL_OUTCOME_UNREACHABLE;
    if (call->call % 11 == 5) ended->outcome = OUTCALL_OUTCOME_LIMITED;
}

static bool world_at(int64_t from) {
    return viva_sync_scene_open() && bench_cal_event(1, from + 3 * HOUR, from + 9 * HOUR, BENCH_CAL_PUBLISHED) &&
           viva_sync_bench_sale(1, from + 30 * 60);
}

static void run_by_need(int64_t from, int64_t until) {
    int64_t now = from;
    uint32_t missed = 0;
    while (now < until) {
        viva_sync_world world = {.money = viva_sync_bench_money(), .venue = viva_sync_bench_venue(), .now_utc = now};
        uint32_t need;
        scene_tick(now, missed, answers);
        need = viva_sync_need_s(viva_sync_scene_state(), &world, true);
        if (need == VIVA_SYNC_NEED_NONE) return;
        missed = need - 1u;
        now += need;
    }
}

static bool same_calls(void) {
    if (viva_sync_scene_count() != every_second_count) return false;
    for (uint32_t index = 0; index < every_second_count; index++) {
        const scene_call *call = scene_nth(index);
        if (call->at_utc != every_second[index].at_utc || call->operation != every_second[index].operation) return false;
    }
    return true;
}

static void t_a_scene_woken_by_need_matches_one_ticked_every_second(ctest_t *test) {
    int64_t from = NOON + 2 * HOUR;
    CHECK(test, world_at(from));
    viva_sync_scene_run(from, from + 12 * HOUR, 1, answers);
    every_second_count = viva_sync_scene_count() < LOG_CAP ? viva_sync_scene_count() : LOG_CAP;
    for (uint32_t index = 0; index < every_second_count; index++) every_second[index] = *scene_nth(index);
    CHECK(test, every_second_count > 40 && every_second_count < LOG_CAP);
    CHECK(test, world_at(from));
    run_by_need(from, from + 12 * HOUR);
    CHECK(test, same_calls());
}

CTEST_SUITE("viva_sync_clock",
            {"a_wall_clock_set_back_does_not_delay_a_deadline", t_a_wall_clock_set_back_does_not_delay_a_deadline},
            {"a_wall_clock_set_forward_does_not_end_one_early", t_a_wall_clock_set_forward_does_not_end_one_early},
            {"a_long_stall_ends_every_deadline_at_the_first_tick", t_a_long_stall_ends_every_deadline_at_the_first_tick},
            {"a_count_set_outside_a_tick_starts_at_the_next_tick", t_a_count_set_outside_a_tick_starts_at_the_next_tick},
            {"the_failing_age_counts_ticks_not_the_wall_clock", t_the_failing_age_counts_ticks_not_the_wall_clock},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"a_scene_woken_by_need_matches_one_ticked_every_second",
             t_a_scene_woken_by_need_matches_one_ticked_every_second})
