#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

enum { SPACE_LEFT = 100 };

static void seconds_pass(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        kit_advance(1000);
        (void)clock_kit_turn();
    }
}

static void check_tick(ctest_t *test, const clock_tick *tick, clock_tick expected) {
    CHECK_EQ_U64(test, tick->missed, expected.missed);
    CHECK_EQ_U64(test, tick->at_s, expected.at_s);
    CHECK_EQ_U64(test, tick->asked_s, expected.asked_s);
}

static void hold_horn_from_second_1(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    kit_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_LOW_SPACE);
    seconds_pass(1);
    CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, clock_kit_clock.front, HORN);
}

static void t_no_second_tick_is_decided_while_one_is_held(ctest_t *test) {
    hold_horn_from_second_1(test);
    seconds_pass(1);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 9, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 1);
    seconds_pass(3);
    CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, HORN), 0);
    kit_space_back();
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    seconds_pass(1);
    CHECK(test, !drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
    seconds_pass(12);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    CHECK_EQ_U64(test, kit_tick_count, 1);
}

static void t_a_held_tick_absorbs_its_hold_and_keeps_asked_s(ctest_t *test) {
    hold_horn_from_second_1(test);
    seconds_pass(4);
    kit_advance(500);
    kit_space_back();
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    check_tick(test, kit_tick_at(HORN, 0), (clock_tick){.missed = 5, .at_s = 6, .asked_s = 1});
    CHECK_EQ_U64(test, kit_tallies[HORN].seconds, 6);
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, HORN), 6);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 2, 6)));
    seconds_pass(2);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 2);
    check_tick(test, kit_tick_at(HORN, 1), (clock_tick){.missed = 1, .at_s = 8, .asked_s = 8});
}

static void t_one_held_tick_does_not_hold_another_binding(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    kit_advance(1000);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_QUIET, 0), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
    CHECK(test, !drvclock_holding(&clock_kit_clock, BEAT));
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 0);
    CHECK_EQ_U64(test, kit_tallies[HORN].asks, 1);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    check_tick(test, kit_tick_at(HORN, 0), (clock_tick){.missed = 1, .at_s = 2, .asked_s = 1});
    check_tick(test, kit_tick_at(BEAT, 0), (clock_tick){.missed = 0, .at_s = 1, .asked_s = 1});
}

static void t_two_held_ticks_both_go_in_when_space_returns(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 2, 0)));
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    kit_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_LOW_SPACE);
    seconds_pass(3);
    CHECK_EQ_U64(test, clock_kit_clock.front, BEAT);
    CHECK(test, drvclock_holding(&clock_kit_clock, BEAT));
    CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
    CHECK(test, !drvclock_holding(&clock_kit_clock, DRUM));
    kit_space_back();
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    seconds_pass(1);
    CHECK_EQ_U64(test, clock_kit_clock.front, DRVCLOCK_NO_BINDING);
    check_tick(test, kit_tick_at(BEAT, 0), (clock_tick){.missed = 3, .at_s = 4, .asked_s = 1});
    check_tick(test, kit_tick_at(HORN, 0), (clock_tick){.missed = 3, .at_s = 4, .asked_s = 2});
    CHECK_EQ_U64(test, kit_tick_count, 2);
}

static void t_a_held_tick_is_offered_by_the_loop_before_any_take(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    kit_advance(1000);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_WAKE, 4), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[HORN].wakes, 1);
    CHECK(test, !drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    check_tick(test, kit_tick_at(HORN, 0), (clock_tick){.missed = 0, .at_s = 1, .asked_s = 1});
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, HORN), 1);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 5);
    CHECK_EQ_U64(test, clock_kit_clock.front, DRVCLOCK_NO_BINDING);
}

static void t_a_defect_beside_a_held_tick_closes_the_host(ctest_t *test) {
    clock_kit_reset();
    clock_kit_set.bindings[1] = (drvclock_binding){.system = CALM, .tick_kind = DESK_ASK + 5, .wake_kind = 0};
    CHECK(test, clock_kit_open());
    for (uint32_t input = 0; input < KIT_INBOX_INPUTS; input++) {
        CHECK_EQ_I64(test, kit_push(BAND, ACT_QUIET, 0), EVHOST_OK);
    }
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_HOST);
    CHECK_EQ_U64(test, clock_kit_clock.front, BEAT);
    CHECK(test, clock_kit_clock.stopped);
    CHECK_EQ_I64(test, clock_kit_clock.inlet.last_rc, EVHOST_NOT_INPUT);
    CHECK(test, !evhost_is_open(&clock_kit_host));
}

CTEST_SUITE("drvclock_hold",
            {"no_second_tick_is_decided_while_one_is_held", t_no_second_tick_is_decided_while_one_is_held},
            {"a_held_tick_absorbs_its_hold_and_keeps_asked_s", t_a_held_tick_absorbs_its_hold_and_keeps_asked_s},
            {"one_held_tick_does_not_hold_another_binding", t_one_held_tick_does_not_hold_another_binding},
            {"two_held_ticks_both_go_in_when_space_returns", t_two_held_ticks_both_go_in_when_space_returns},
            {"a_held_tick_is_offered_by_the_loop_before_any_take", t_a_held_tick_is_offered_by_the_loop_before_any_take},
            {"a_defect_beside_a_held_tick_closes_the_host", t_a_defect_beside_a_held_tick_closes_the_host})
