#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

enum { SPACE_LEFT = 100, HELD_TURNS = 5 };

static bool dense_open(void) {
    clock_kit_reset();
    kit_mode(DRVCLOCK_DENSE);
    return clock_kit_open();
}

static void t_dense_mode_ticks_every_second(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turns(3, 1000), DRVLOOP_OK);
    for (uint8_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, kit_tallies[binding].ticks, 3);
        CHECK_EQ_U64(test, kit_tallies[binding].seconds, 3);
        for (uint32_t position = 0; position < 3; position++) {
            CHECK_EQ_U64(test, kit_tick_at(binding, position)->missed, 0);
        }
    }
    CHECK_EQ_U64(test, kit_tallies[BEAT].starts, 1);
    CHECK_EQ_U64(test, kit_desk.asks, 0);
}

static void t_dense_mode_writes_at_s_and_leaves_asked_s_0(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turns(4, 1000), DRVLOOP_OK);
    kit_advance(1000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    for (uint8_t binding = 0; binding < KIT_BINDINGS; binding++) {
        for (uint32_t position = 0; position < 4; position++) {
            CHECK_EQ_U64(test, kit_tick_at(binding, position)->at_s, position);
            CHECK_EQ_U64(test, kit_tick_at(binding, position)->asked_s, 0);
            CHECK_EQ_U64(test, kit_tick_at(binding, position)->reserved, 0);
        }
        CHECK_EQ_U64(test, kit_tick_at(binding, 4)->at_s, 5);
        CHECK_EQ_U64(test, kit_tick_at(binding, 4)->missed, 1);
        CHECK_EQ_U64(test, kit_tick_at(binding, 4)->asked_s, 0);
    }
}

static void t_a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turns(10, 400), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 4);
    CHECK_EQ_U64(test, kit_tallies[BEAT].seconds, 4);
    CHECK_EQ_I64(test, clock_kit_turns(1, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 5);
    CHECK_EQ_I64(test, clock_kit_turns(5, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 5);
}

static void t_many_seconds_in_one_turn_are_one_tick(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    kit_advance(2000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, 1);
    kit_advance(10000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, 9);
    kit_advance(3600000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 4);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, 3599);
    CHECK_EQ_U64(test, kit_tallies[BEAT].seconds, 1u + 2u + 10u + 3600u);
    CHECK_EQ_U64(test, kit_tallies[HORN].seconds, 1u + 2u + 10u + 3600u);
}

static void t_a_backward_step_ticks_nothing_until_the_next_second(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    kit_advance(1500);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    kit_rewind(3000);
    CHECK_EQ_I64(test, clock_kit_turns(3, 500), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 2);
    CHECK_EQ_U64(test, kit_mono(), KIT_MONO_START);
    kit_advance(1999);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 2);
    kit_advance(1);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 3);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, 0);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, 2);
}

static void t_a_held_tick_takes_the_seconds_that_pass_while_it_waits(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    kit_space_left(SPACE_LEFT);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_LOW_SPACE);
    for (uint32_t turn = 0; turn < HELD_TURNS; turn++) {
        kit_advance(turn == 0 ? 1000u : 1000u + turn);
        CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_LOW_SPACE);
        CHECK(test, drvclock_holding(&clock_kit_clock, BEAT));
        CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, BEAT), 0);
    }
    kit_space_back();
    CHECK_EQ_I64(test, clock_kit_turns(2, 0), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 2);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, HELD_TURNS - 1u);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, HELD_TURNS);
    CHECK_EQ_U64(test, kit_tallies[BEAT].seconds, 1u + HELD_TURNS);
    CHECK_EQ_U64(test, kit_tallies[HORN].seconds, 1u + HELD_TURNS);
}

static void t_a_held_first_tick_counts_second_0_too(ctest_t *test) {
    CHECK(test, dense_open());
    for (uint32_t second = 0; second < 3; second++) {
        CHECK_EQ_I64(test, kit_push(SOLO, ACT_QUIET, 0), EVHOST_OK);
        CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
        CHECK(test, drvclock_holding(&clock_kit_clock, HORN));
        kit_advance(1000);
    }
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, !drvclock_holding(&clock_kit_clock, HORN));
    CHECK_EQ_U64(test, kit_tallies[HORN].asks, 3);
    CHECK_EQ_U64(test, kit_tallies[HORN].ticks, 1);
    CHECK_EQ_U64(test, kit_tallies[HORN].last.missed, 3);
    CHECK_EQ_U64(test, kit_tallies[HORN].last.at_s, 3);
    CHECK_EQ_U64(test, kit_tallies[HORN].seconds, 4);
    CHECK_EQ_U64(test, kit_tallies[BEAT].seconds, 4);
}

static void t_the_seconds_while_the_process_was_down_are_not_ticked(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turns(3, 1000), DRVLOOP_OK);
    CHECK(test, clock_kit_restart());
    kit_advance(30000);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 4);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, 0);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, 0);
    CHECK_EQ_U64(test, kit_tallies[BEAT].starts, 2);
    CHECK_EQ_I64(test, clock_kit_turns(2, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 5);
}

static void t_wakes_and_refusals_add_no_tick_in_dense_mode(ctest_t *test) {
    CHECK(test, dense_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 4, 0)));
    CHECK(test, kit_take(clock_kit_refusal(BAND, 30, BAND)));
    CHECK_EQ_I64(test, clock_kit_turns(3, 300), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 1);
    kit_advance(100);
    CHECK_EQ_I64(test, clock_kit_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 4);
    CHECK_EQ_U64(test, kit_tallies[DRUM].ticks, 4);
    CHECK_EQ_U64(test, kit_tallies[HORN].ticks, 4);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 4);
}

CTEST_SUITE("drvclock_dense", {"dense_mode_ticks_every_second", t_dense_mode_ticks_every_second},
            {"dense_mode_writes_at_s_and_leaves_asked_s_0", t_dense_mode_writes_at_s_and_leaves_asked_s_0},
            {"a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second",
             t_a_fraction_of_a_second_repeatedly_ticks_once_per_whole_second},
            {"many_seconds_in_one_turn_are_one_tick", t_many_seconds_in_one_turn_are_one_tick},
            {"a_backward_step_ticks_nothing_until_the_next_second",
             t_a_backward_step_ticks_nothing_until_the_next_second},
            {"a_held_tick_takes_the_seconds_that_pass_while_it_waits",
             t_a_held_tick_takes_the_seconds_that_pass_while_it_waits},
            {"a_held_first_tick_counts_second_0_too", t_a_held_first_tick_counts_second_0_too},
            {"the_seconds_while_the_process_was_down_are_not_ticked",
             t_the_seconds_while_the_process_was_down_are_not_ticked},
            {"wakes_and_refusals_add_no_tick_in_dense_mode", t_wakes_and_refusals_add_no_tick_in_dense_mode})
