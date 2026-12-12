#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { FAR_S = 900, NEAR_S = 7, LATER_S = 40, AT_S = 5000, ASKED_S = 30, CALL_S = 60, MICROS = 1000000 };

static evtest_wake_record seen;
static uint32_t seen_outputs;

static const viva_sync_sync *state(void) {
    return viva_sync_bench_sync();
}

static bool step_seen(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = bench_now() * MICROS};
    memset(&seen, 0, sizeof seen);
    if (evtest_kit_deliver(viva_sync_bench_kit(), &event) != EVTEST_OK) return false;
    seen_outputs = viva_sync_bench_outputs() + evtest_wake_count(&viva_sync_bench_kit()->bench);
    (void)evtest_wake(&viva_sync_bench_kit()->bench, 0, &seen);
    return evtest_kit_fold_delivery(viva_sync_bench_kit(), &event) == EVTEST_OK;
}

static void far_wake(viva_sync_sync *image) {
    image->wake_s = FAR_S;
}

static void no_wake(viva_sync_sync *image) {
    image->wake_s = 0;
}

static void one_wake(viva_sync_sync *image) {
    image->wake_s = 1;
}

static bool quiet_and(void (*change)(viva_sync_sync *image)) {
    return viva_sync_bench_reset() && viva_sync_bench_quiet() && bench_edit(change);
}

static bool step_run_wanted(void) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = SYNC_ADAPTER_VIVA;
    return step_seen(BENCH_RUN_WANTED, &wanted, sizeof wanted);
}

static bool step_tick(uint32_t at_s, uint32_t asked_s) {
    clock_tick tick = {.missed = 0, .at_s = at_s, .asked_s = asked_s};
    return step_seen(VIVA_CLOCK_TICK, &tick, sizeof tick);
}

static bool step_rejected(void) {
    notify_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.kind = VIVA_NOTIFY_ADAPTER_FAILING;
    rejected.reason = 1;
    viva_sync_failing_subject(bench_night(BENCH_EVENING), rejected.subject);
    return step_seen(OUTSIDE_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected);
}

static bool fold_wake(uint32_t after_s) {
    clock_wake wake = {.after_s = after_s, .from_s = 0};
    return viva_sync_bench_fold(VIVA_CLOCK_WAKE, &wake, sizeof wake, true) == EVTEST_OK;
}

static void t_a_tick_posts_one_wake_of_the_need_from_its_second(ctest_t *test) {
    CHECK(test, quiet_and(no_wake));
    CHECK(test, step_tick(AT_S, ASKED_S));
    CHECK_EQ_U64(test, seen.from_s, AT_S);
    CHECK(test, seen.after_s >= 1);
    CHECK_EQ_U64(test, state()->wake_s, seen.after_s);
}

static void t_a_call_in_flight_posts_the_give_up_count(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_CALL], CALL_S);
    CHECK(test, step_tick(AT_S, 1));
    CHECK_EQ_U64(test, seen.after_s, CALL_S - 1u);
    CHECK_EQ_U64(test, state()->wake_s, CALL_S - 1u);
}

static void t_a_failed_answer_waits_its_retry_count_from_the_next_tick(ctest_t *test) {
    outcall_done answer;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES) && viva_sync_bench_quiet() && bench_edit(no_wake));
    answer = bench_outcall_done(OUTCALL_OUTCOME_UNREACHABLE, NULL);
    CHECK(test, step_seen(VIVA_OUTCALL_DONE, &answer, sizeof answer));
    CHECK_EQ_U64(test, state()->left_s[VIVA_SYNC_COUNT_RETRY], VIVA_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK(test, step_tick(AT_S, 1));
    CHECK(test, seen.after_s >= VIVA_SYNC_RETRY_BASE_S - 1u);
}

static void t_run_wanted_posts_1(ctest_t *test) {
    CHECK(test, quiet_and(far_wake));
    CHECK(test, step_run_wanted());
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, seen.from_s, 0);
    CHECK_EQ_U64(test, state()->wake_s, 1);
}

static void t_run_wanted_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    CHECK(test, quiet_and(one_wake));
    CHECK(test, step_run_wanted());
    CHECK_EQ_U64(test, seen_outputs, 0);
    CHECK_EQ_U64(test, state()->wake_s, 1);
}

static void t_pull_again_posts_1(ctest_t *test) {
    viva_pull_again again;
    viva_arg arg = viva_sync_bench_arg(BENCH_EVENING);
    CHECK(test, quiet_and(far_wake));
    memset(&again, 0, sizeof again);
    again.operation = VIVA_OP_SALES;
    memcpy(again.arg, &arg, sizeof again.arg);
    CHECK(test, step_seen(VIVA_PULL_AGAIN, &again, sizeof again));
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, state()->wake_s, 1);
}

static void t_a_new_card_mark_or_event_posts_1(ctest_t *test) {
    bank_cardpay_mark mark;
    calendar_drop_event drop;
    CHECK(test, quiet_and(far_wake));
    memset(&mark, 0, sizeof mark);
    mark.up_to_utc = BENCH_EVENING;
    CHECK(test, step_seen(OUTSIDE_FOREIGN_BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark));
    CHECK_EQ_U64(test, seen.after_s, 1);
    CHECK_EQ_U64(test, state()->wake_s, 1);
    memset(&drop, 0, sizeof drop);
    CHECK(test, step_seen(OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop));
    CHECK_EQ_U64(test, seen_outputs, 0);
    CHECK(test, quiet_and(far_wake));
    CHECK(test, step_seen(OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop));
    CHECK_EQ_U64(test, seen.after_s, 1);
}

static void t_a_quiet_step_behind_a_nearer_wake_posts_nothing(ctest_t *test) {
    CHECK(test, quiet_and(one_wake));
    CHECK(test, step_rejected());
    CHECK_EQ_U64(test, seen_outputs, 0);
}

static void t_own_wakes_fold_to_the_least_and_a_tick_clears_them(ctest_t *test) {
    clock_tick tick = {.missed = 0};
    CHECK(test, quiet_and(no_wake));
    CHECK(test, fold_wake(LATER_S) && fold_wake(NEAR_S) && fold_wake(LATER_S));
    CHECK_EQ_U64(test, state()->wake_s, NEAR_S);
    CHECK_EQ_I64(test, viva_sync_bench_fold(VIVA_CLOCK_TICK, &tick, sizeof tick, true), EVTEST_OK);
    CHECK_EQ_U64(test, state()->wake_s, 0);
}

static void t_the_need_is_the_tick_handlers_next_act(ctest_t *test) {
    clockwake_need need;
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_SALES));
    need = viva_sync_need(state(), viva_sync_bench_money(), viva_sync_bench_venue(), (int64_t)BENCH_EVENING * MICROS);
    CHECK_EQ_U64(test, need.seconds, CALL_S);
    CHECK(test, !need.data_time);
    need = viva_sync_need(state(), viva_sync_bench_money(), viva_sync_bench_venue(), INT64_MIN);
    CHECK_EQ_U64(test, need.seconds, CALL_S);
    CHECK_EQ_U64(test, viva_sync_need(NULL, viva_sync_bench_money(), NULL, 0).seconds, 0);
}

static void t_the_probe_names_the_selector_and_the_wake(ctest_t *test) {
    CHECK(test, strcmp(viva_sync_clock_probe.selector, "viva.sync") == 0);
    CHECK_EQ_U64(test, viva_sync_clock_probe.wake_offset, offsetof(viva_sync_sync, wake_s));
    CHECK(test, viva_sync_clock_probe.need == viva_sync_need_view);
}

CTEST_SUITE("viva_sync_wake",
            {"a_tick_posts_one_wake_of_the_need_from_its_second", t_a_tick_posts_one_wake_of_the_need_from_its_second},
            {"a_call_in_flight_posts_the_give_up_count", t_a_call_in_flight_posts_the_give_up_count},
            {"a_failed_answer_waits_its_retry_count_from_the_next_tick",
             t_a_failed_answer_waits_its_retry_count_from_the_next_tick},
            {"run_wanted_posts_1", t_run_wanted_posts_1},
            {"run_wanted_behind_a_wake_of_1_posts_nothing", t_run_wanted_behind_a_wake_of_1_posts_nothing},
            {"pull_again_posts_1", t_pull_again_posts_1},
            {"a_new_card_mark_or_event_posts_1", t_a_new_card_mark_or_event_posts_1},
            {"a_quiet_step_behind_a_nearer_wake_posts_nothing", t_a_quiet_step_behind_a_nearer_wake_posts_nothing},
            {"own_wakes_fold_to_the_least_and_a_tick_clears_them", t_own_wakes_fold_to_the_least_and_a_tick_clears_them},
            {"the_need_is_the_tick_handlers_next_act", t_the_need_is_the_tick_handlers_next_act},
            {"the_probe_names_the_selector_and_the_wake", t_the_probe_names_the_selector_and_the_wake})
