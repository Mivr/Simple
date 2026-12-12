#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/clockcheck/tests/clockkit.h"

static clockkit kit;

static void started(void) {
    clockkit_init(&kit);
    clockkit_start(&kit);
    clockkit_wake(&kit, KIT_SCOPE_A, 1, 0);
    clockkit_wake(&kit, KIT_SCOPE_B, 1, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 1, 1);
    clockkit_tick(&kit, KIT_SCOPE_B, 1, 1);
}

static void t_l1_ticks_that_count_their_missed_seconds_pass(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 3, 1);
    clockkit_tick(&kit, KIT_SCOPE_A, 4, 4);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.ticks, 3);
    CHECK(test, clockkit_said(&kit, "1 processes, 3 ticks, 3 wakes, 0 refusals, 0 skipped: ok"));
}

static void t_l1_a_wrong_missed_count_fails(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 3, 1);
    clockkit_raw_tick(&kit, KIT_SCOPE_A, (clock_tick){.missed = 0, .at_s = 4, .asked_s = 4});
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L1);
    CHECK_EQ_U64(test, kit.report.scope, KIT_SCOPE_A);
    CHECK(test, clockkit_said(&kit, "L1 failed: process 1, system desk, scope 3, group"));
}

static void t_l1_a_second_that_does_not_increase_fails(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 1, 1);
    clockkit_raw_tick(&kit, KIT_SCOPE_A, (clock_tick){.missed = UINT32_MAX, .at_s = 1, .asked_s = 1});
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L1);
}

static void t_l2_a_wake_from_its_own_tick_passes(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_B, 2, 1);
    clockkit_tick(&kit, KIT_SCOPE_B, 3, 3);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
}

static void t_l2_a_wake_from_a_second_that_never_ticked_fails(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 2, 7);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L2);
}

static void t_l3_a_wake_from_no_tick_is_placed_by_the_stamps(ctest_t *test) {
    started();
    clockkit_at(&kit, 2);
    clockkit_wake(&kit, KIT_SCOPE_A, 4, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 6, 6);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.skips, 0);
}

static void t_l3_an_unplaced_wake_open_at_a_restart_fails(ctest_t *test) {
    started();
    clockkit_at(&kit, 2);
    kit.skew_s = -5;
    clockkit_wake(&kit, KIT_SCOPE_A, 60, 0);
    clockkit_start(&kit);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L3);
}

static void t_a_skipped_l3_fails_under_a_controlled_clock(ctest_t *test) {
    started();
    clockkit_at(&kit, 2);
    kit.skew_s = -5;
    clockkit_wake(&kit, KIT_SCOPE_A, 1, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 3, 3);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.skips, 2);
    CHECK(test, clockkit_said(&kit, "L3 skipped: process 1, system desk, scope 3: a stamp went back or is unknown"));
    CHECK(test, clockkit_said(&kit, "L3 skipped: process 1, system desk, scope 4: a stamp went back or is unknown"));
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_SKIPPED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L3);
}

static void t_l4_a_tick_at_the_due_second_passes(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 5, 1);
    clockkit_tick(&kit, KIT_SCOPE_A, 6, 6);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
}

static void t_l4_a_tick_asked_after_the_due_second_fails(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 5, 1);
    clockkit_tick(&kit, KIT_SCOPE_A, 9, 9);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L4);
}

static void t_l4_a_wake_left_unanswered_while_the_process_lives_fails(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 5, 1);
    clockkit_at(&kit, 20);
    clockkit_wake(&kit, KIT_SCOPE_B, 30, 0);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L4);
    CHECK_EQ_U64(test, kit.report.scope, KIT_SCOPE_A);
}

static void t_a_wake_pending_at_a_restart_before_its_second_passes(ctest_t *test) {
    started();
    clockkit_wake(&kit, KIT_SCOPE_A, 60, 1);
    clockkit_at(&kit, 5);
    clockkit_start(&kit);
    clockkit_wake(&kit, KIT_SCOPE_A, 1, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 1, 1);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.processes, 2);
}

static void t_l5_a_tick_nobody_asked_for_fails(ctest_t *test) {
    started();
    clockkit_tick(&kit, KIT_SCOPE_A, 2, 2);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L5);
}

static void t_l5_a_tick_long_before_its_free_wake_fails(ctest_t *test) {
    started();
    clockkit_at(&kit, 2);
    clockkit_wake(&kit, KIT_SCOPE_A, 30, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 3, 3);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L5);
}

static void t_l6_a_refusal_ticks_every_binding_of_its_system(ctest_t *test) {
    started();
    clockkit_at(&kit, 3);
    clockkit_refusal(&kit);
    clockkit_tick(&kit, KIT_SCOPE_A, 4, 4);
    clockkit_tick(&kit, KIT_SCOPE_B, 4, 4);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.refusals, 1);
}

static void t_l6_a_binding_ticked_late_after_a_refusal_fails(ctest_t *test) {
    started();
    clockkit_at(&kit, 3);
    clockkit_refusal(&kit);
    clockkit_tick(&kit, KIT_SCOPE_A, 4, 4);
    clockkit_tick(&kit, KIT_SCOPE_B, 8, 8);
    CHECK_EQ_I64(test, clockkit_check(&kit, false), CLOCKCHECK_FAILED);
    CHECK_EQ_I64(test, kit.report.rule, CLOCKCHECK_L6);
    CHECK_EQ_U64(test, kit.report.scope, KIT_SCOPE_B);
}

static void t_a_hold_is_reported_not_failed(ctest_t *test) {
    clockkit_init(&kit);
    clockkit_start(&kit);
    clockkit_wake(&kit, KIT_SCOPE_A, 1, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 3, 1);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.holds, 1);
    CHECK_EQ_U64(test, kit.report.hold_most_s, 2);
    CHECK(test, clockkit_said(&kit, "clockcheck: holds 1, the longest 2 s"));
}

static void t_a_dense_stretch_is_skipped_with_a_line(ctest_t *test) {
    clockkit_init(&kit);
    clockkit_start(&kit);
    clockkit_tick(&kit, KIT_SCOPE_A, 0, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 1, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 2, 0);
    clockkit_wake(&kit, KIT_SCOPE_A, 5, 2);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.first_ticks, 1);
    CHECK_EQ_U64(test, kit.report.dense_ticks, 2);
    CHECK_EQ_U64(test, kit.report.ticks, 0);
    CHECK(test, clockkit_said(&kit, "clockcheck: process 1, system desk, scope 3: dense, 2 ticks skipped"));
}

static void t_a_first_turn_tick_serves_the_start_wake(ctest_t *test) {
    clockkit_init(&kit);
    clockkit_start(&kit);
    clockkit_wake(&kit, KIT_SCOPE_A, 2, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 0, 0);
    clockkit_wake(&kit, KIT_SCOPE_A, 9, 0);
    clockkit_tick(&kit, KIT_SCOPE_A, 9, 9);
    CHECK_EQ_I64(test, clockkit_check(&kit, true), CLOCKCHECK_OK);
    CHECK_EQ_U64(test, kit.report.first_ticks, 1);
    CHECK_EQ_U64(test, kit.report.ticks, 1);
    CHECK_EQ_U64(test, kit.report.dense_ticks, 0);
}

CTEST_SUITE("clockcheck_rules",
            {"l1_ticks_that_count_their_missed_seconds_pass", t_l1_ticks_that_count_their_missed_seconds_pass},
            {"l1_a_wrong_missed_count_fails", t_l1_a_wrong_missed_count_fails},
            {"l1_a_second_that_does_not_increase_fails", t_l1_a_second_that_does_not_increase_fails},
            {"l2_a_wake_from_its_own_tick_passes", t_l2_a_wake_from_its_own_tick_passes},
            {"l2_a_wake_from_a_second_that_never_ticked_fails", t_l2_a_wake_from_a_second_that_never_ticked_fails},
            {"l3_a_wake_from_no_tick_is_placed_by_the_stamps", t_l3_a_wake_from_no_tick_is_placed_by_the_stamps},
            {"l3_an_unplaced_wake_open_at_a_restart_fails", t_l3_an_unplaced_wake_open_at_a_restart_fails},
            {"a_skipped_l3_fails_under_a_controlled_clock", t_a_skipped_l3_fails_under_a_controlled_clock},
            {"l4_a_tick_at_the_due_second_passes", t_l4_a_tick_at_the_due_second_passes},
            {"l4_a_tick_asked_after_the_due_second_fails", t_l4_a_tick_asked_after_the_due_second_fails},
            {"l4_a_wake_left_unanswered_while_the_process_lives_fails",
             t_l4_a_wake_left_unanswered_while_the_process_lives_fails},
            {"a_wake_pending_at_a_restart_before_its_second_passes", t_a_wake_pending_at_a_restart_before_its_second_passes},
            {"l5_a_tick_nobody_asked_for_fails", t_l5_a_tick_nobody_asked_for_fails},
            {"l5_a_tick_long_before_its_free_wake_fails", t_l5_a_tick_long_before_its_free_wake_fails},
            {"l6_a_refusal_ticks_every_binding_of_its_system", t_l6_a_refusal_ticks_every_binding_of_its_system},
            {"l6_a_binding_ticked_late_after_a_refusal_fails", t_l6_a_binding_ticked_late_after_a_refusal_fails},
            {"a_hold_is_reported_not_failed", t_a_hold_is_reported_not_failed},
            {"a_dense_stretch_is_skipped_with_a_line", t_a_dense_stretch_is_skipped_with_a_line},
            {"a_first_turn_tick_serves_the_start_wake", t_a_first_turn_tick_serves_the_start_wake})
