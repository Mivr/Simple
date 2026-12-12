#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

enum { SPACE_LEFT = 100 };

typedef struct wake_case {
    uint32_t second;
    uint32_t after_s;
    uint32_t from_s;
    uint32_t due;
} wake_case;

static void seconds_pass(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        kit_advance(1000);
        (void)clock_kit_turn();
    }
}

static void t_nothing_survives_a_restart_and_second_0_is_the_first_turn(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 2, 0)));
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 9, 0)));
    seconds_pass(3);
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, BEAT), 2);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 9);
    CHECK(test, clock_kit_restart());
    kit_advance(7300);
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, BEAT), 0);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
    CHECK(test, !clock_kit_clock.started);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, clock_kit_clock.origin_ms, kit_mono());
    seconds_pass(15);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    CHECK_EQ_U64(test, kit_tick_at(HORN, 0)->at_s, 0);
    CHECK_EQ_U64(test, kit_tick_at(HORN, 0)->missed, 0);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 2);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 1)->at_s, 0);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
}

static void t_a_wake_is_due_at_least_1_after_its_from_s_or_its_delivery(ctest_t *test) {
    static const wake_case cases[] = {
        {.second = 6, .after_s = 4, .from_s = 0, .due = 10}, {.second = 6, .after_s = 0, .from_s = 0, .due = 7},
        {.second = 6, .after_s = 4, .from_s = 3, .due = 7},  {.second = 6, .after_s = 0, .from_s = 6, .due = 7},
        {.second = 6, .after_s = 1, .from_s = 7, .due = 7},  {.second = 6, .after_s = 2, .from_s = 1, .due = 3},
    };
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(6);
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        clock_kit_clock.states[BEAT].due_s = 0;
        CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, cases[index].after_s, cases[index].from_s)));
        CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), cases[index].due);
    }
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 30, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 3);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 1)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 2);
}

static void t_a_due_binding_without_a_held_tick_ticks_once_for_its_second(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 2, 0)));
    seconds_pass(2);
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 1, 1)));
    CHECK_EQ_I64(test, clock_kit_turns(4, 200), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 1);
    CHECK_EQ_U64(test, kit_tick_at(DRUM, 0)->missed, 1);
    CHECK_EQ_U64(test, kit_tick_at(DRUM, 0)->at_s, 2);
    CHECK_EQ_U64(test, kit_tick_at(DRUM, 0)->asked_s, 2);
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, DRUM), 2);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 2);
    kit_advance(200);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 2);
    CHECK_EQ_U64(test, kit_tick_at(DRUM, 1)->missed, 0);
    CHECK_EQ_U64(test, kit_tick_at(DRUM, 1)->at_s, 3);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 0);
}

static void t_a_tick_that_cannot_be_pushed_is_held_and_offered_first(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 2, 0)));
    seconds_pass(1);
    kit_advance(1000);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_QUIET, 0), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, clock_kit_clock.inlet.holding);
    CHECK_EQ_U64(test, clock_kit_clock.front, HORN);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 2);
    kit_advance(1000);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_WAKE, 5), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    CHECK_EQ_U64(test, kit_tick_at(HORN, 0)->missed, 2);
    CHECK_EQ_U64(test, kit_tick_at(HORN, 0)->at_s, 3);
    CHECK_EQ_U64(test, kit_tick_at(HORN, 0)->asked_s, 2);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 8);
    CHECK(test, !clock_kit_clock.inlet.holding);
}

static void t_a_kind_0_outlet_with_a_cause_ticks_every_binding_of_its_system(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 10, 0)));
    seconds_pass(2);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_REFUSE, 0), EVHOST_OK);
    CHECK_EQ_I64(test, kit_push(BAND, ACT_REFUSE, 0), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    for (uint16_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, binding), 3);
    }
    seconds_pass(1);
    for (uint8_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, kit_ticks_of(binding), 1);
        CHECK_EQ_U64(test, kit_tick_at(binding, 0)->asked_s, 3);
    }
    seconds_pass(10);
    CHECK_EQ_U64(test, kit_tick_count, 3);
}

static void t_the_clock_reads_only_its_port_and_holds_a_backward_reading(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    kit_advance(4200);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 5);
    kit_rewind(4000);
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 5);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, clock_kit_clock.now_s, 4);
    CHECK_EQ_U64(test, kit_tick_count, 0);
    kit_advance(4800);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tick_count, 2);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 0)->at_s, 5);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, 5);
}

static void t_seconds_stop_at_the_top_of_u32(ctest_t *test) {
    clock_kit_reset();
    kit_mode(DRVCLOCK_DENSE);
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    kit_advance(((uint64_t)UINT32_MAX + 9u) * 1000u);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, UINT32_MAX);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.missed, UINT32_MAX - 1u);
    CHECK_EQ_U64(test, kit_tallies[BEAT].seconds, 1u + (uint64_t)UINT32_MAX);
    kit_mono_set(UINT64_MAX);
    CHECK_EQ_I64(test, clock_kit_turns(3, 1000), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].ticks, 2);
    CHECK_EQ_U64(test, kit_tallies[BEAT].last.at_s, UINT32_MAX);
}

CTEST_SUITE("drvclock_rules",
            {"nothing_survives_a_restart_and_second_0_is_the_first_turn",
             t_nothing_survives_a_restart_and_second_0_is_the_first_turn},
            {"a_wake_is_due_at_least_1_after_its_from_s_or_its_delivery",
             t_a_wake_is_due_at_least_1_after_its_from_s_or_its_delivery},
            {"a_due_binding_without_a_held_tick_ticks_once_for_its_second",
             t_a_due_binding_without_a_held_tick_ticks_once_for_its_second},
            {"a_tick_that_cannot_be_pushed_is_held_and_offered_first",
             t_a_tick_that_cannot_be_pushed_is_held_and_offered_first},
            {"a_kind_0_outlet_with_a_cause_ticks_every_binding_of_its_system",
             t_a_kind_0_outlet_with_a_cause_ticks_every_binding_of_its_system},
            {"the_clock_reads_only_its_port_and_holds_a_backward_reading",
             t_the_clock_reads_only_its_port_and_holds_a_backward_reading},
            {"seconds_stop_at_the_top_of_u32", t_seconds_stop_at_the_top_of_u32})
