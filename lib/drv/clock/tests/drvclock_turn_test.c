#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

static void seconds_pass(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        kit_advance(1000);
        (void)clock_kit_turn();
    }
}

static uint32_t idle_ms(void) {
    drv port = drvclock_driver(&clock_kit_clock);
    return port.idle_ms(port.self);
}

static void t_no_tick_while_the_clock_has_not_passed_the_last(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 3, 0)));
    seconds_pass(3);
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, BEAT), 3);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 1)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 2);
    kit_advance(999);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, idle_ms(), 1);
    kit_advance(1);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 2);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->missed, 0);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->at_s, 4);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->asked_s, 4);
}

static void t_a_clock_read_backwards_ticks_nothing(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 5, 0)));
    seconds_pass(5);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    kit_rewind(4000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 6);
    CHECK_EQ_U64(test, clock_kit_clock.reading_ms, KIT_MONO_START + 5000);
    seconds_pass(4);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 0);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 2);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 1);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->at_s, 6);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->missed, 0);
}

static void t_bindings_due_in_one_second_give_one_tick_each(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    for (uint32_t after = 1; after <= 3; after++) {
        CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 3, 0)));
        CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 2 + after, 0)));
    }
    seconds_pass(1);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 2, 0)));
    seconds_pass(4);
    for (uint8_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, kit_ticks_of(binding), 1);
        CHECK_EQ_U64(test, kit_tick_at(binding, 0)->at_s, 3);
        CHECK_EQ_U64(test, kit_tick_at(binding, 0)->missed, 2);
        CHECK_EQ_U64(test, kit_tallies[binding].ticks, 1);
    }
}

static void t_idle_ms_waits_for_the_least_due_second(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_U64(test, idle_ms(), 0);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, idle_ms(), UINT32_MAX);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 9, 0)));
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 3, 0)));
    kit_advance(1250);
    CHECK_EQ_U64(test, idle_ms(), 1750);
    kit_advance(2000);
    CHECK_EQ_U64(test, idle_ms(), 0);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, idle_ms(), 5750);
    kit_rewind(2000);
    CHECK_EQ_U64(test, idle_ms(), 5750);
}

static void t_idle_ms_in_dense_mode_is_the_next_whole_second(ctest_t *test) {
    clock_kit_reset();
    kit_mode(DRVCLOCK_DENSE);
    CHECK(test, clock_kit_open());
    CHECK_EQ_U64(test, idle_ms(), 0);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, idle_ms(), 1000);
    kit_advance(400);
    CHECK_EQ_U64(test, idle_ms(), 600);
    CHECK_EQ_U64(test, drvloop_wait_ms(&kit_loop), 600);
    kit_advance(700);
    CHECK_EQ_U64(test, idle_ms(), 0);
}

static void t_a_held_tick_asks_for_a_turn_each_second(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    kit_advance(1300);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_QUIET, 0), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, idle_ms(), 700);
}

static void t_a_tick_push_that_is_a_defect_closes_the_host(ctest_t *test) {
    clock_kit_reset();
    kit_mode(DRVCLOCK_DENSE);
    clock_kit_set.bindings[2] = (drvclock_binding){.system = CALM, .tick_kind = DESK_ASK + 5, .wake_kind = 0};
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_HOST);
    CHECK(test, clock_kit_clock.stopped);
    CHECK_EQ_I64(test, clock_kit_clock.inlet.last_rc, EVHOST_NOT_INPUT);
    CHECK(test, !evhost_is_open(&clock_kit_host));
    CHECK_EQ_U64(test, idle_ms(), UINT32_MAX);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 0);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_HOST);
}

CTEST_SUITE("drvclock_turn",
            {"no_tick_while_the_clock_has_not_passed_the_last", t_no_tick_while_the_clock_has_not_passed_the_last},
            {"a_clock_read_backwards_ticks_nothing", t_a_clock_read_backwards_ticks_nothing},
            {"bindings_due_in_one_second_give_one_tick_each", t_bindings_due_in_one_second_give_one_tick_each},
            {"idle_ms_waits_for_the_least_due_second", t_idle_ms_waits_for_the_least_due_second},
            {"idle_ms_in_dense_mode_is_the_next_whole_second", t_idle_ms_in_dense_mode_is_the_next_whole_second},
            {"a_held_tick_asks_for_a_turn_each_second", t_a_held_tick_asks_for_a_turn_each_second},
            {"a_tick_push_that_is_a_defect_closes_the_host", t_a_tick_push_that_is_a_defect_closes_the_host})
