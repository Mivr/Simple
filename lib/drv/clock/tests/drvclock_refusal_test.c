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

static void check_asked(ctest_t *test, uint8_t binding, uint32_t position, uint32_t at_s) {
    const clock_tick *tick = kit_tick_at(binding, position);
    CHECK_EQ_U64(test, tick->at_s, at_s);
    CHECK_EQ_U64(test, tick->asked_s, at_s);
}

static void t_a_refusal_with_a_cause_ticks_its_system_next_second(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(1);
    kit_advance(1400);
    CHECK_EQ_I64(test, kit_push(BAND, ACT_REFUSE, 0), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[BEAT].asks, 1);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 3);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 3);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 1);
    check_asked(test, BEAT, 0, 3);
    check_asked(test, DRUM, 0, 3);
    CHECK_EQ_U64(test, kit_tick_at(BEAT, 0)->missed, 2);
    seconds_pass(5);
    CHECK_EQ_U64(test, kit_tick_count, 2);
}

static void t_a_refused_routed_input_ticks_its_system(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(4);
    CHECK(test, kit_take(clock_kit_refusal(SOLO, 41, BAND)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 5);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 0);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    check_asked(test, HORN, 0, 5);
    CHECK_EQ_U64(test, kit_tick_count, 1);
}

static void t_a_refusal_routed_back_without_a_cause_ticks_nothing(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(2);
    CHECK(test, kit_take(clock_kit_refusal(BAND, 0, BAND)));
    CHECK(test, kit_take(clock_kit_refusal(SOLO, 0, BAND)));
    for (uint16_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, binding), 0);
    }
    seconds_pass(5);
    CHECK_EQ_U64(test, kit_tick_count, 0);
}

static void t_a_refusal_of_a_system_without_bindings_ticks_nothing(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK_EQ_I64(test, kit_push(CALM, ACT_REFUSE, 0), EVHOST_OK);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_desk.asks, 1);
    CHECK(test, kit_take(clock_kit_refusal(CALM, 12, CALM)));
    CHECK(test, kit_take(clock_kit_refusal(EV_MAX_SYSTEMS, 12, CALM)));
    seconds_pass(4);
    CHECK_EQ_U64(test, kit_tick_count, 0);
    CHECK(test, evhost_is_open(&clock_kit_host));
}

static void t_a_refused_tick_step_ticks_again_each_second(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    kit_drum_refuses = true;
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 2, 0)));
    seconds_pass(5);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 4);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 3);
    check_asked(test, DRUM, 3, 5);
    check_asked(test, BEAT, 0, 3);
    kit_drum_refuses = false;
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 5);
    seconds_pass(4);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 5);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 4);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 0);
}

static void t_a_refused_start_step_is_served_by_the_first_tick(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    kit_advance(3300);
    CHECK(test, kit_take(clock_kit_refusal(SOLO, 2, SOLO)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 1);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
    seconds_pass(3);
    CHECK_EQ_U64(test, kit_tick_count, 0);
}

CTEST_SUITE("drvclock_refusal",
            {"a_refusal_with_a_cause_ticks_its_system_next_second", t_a_refusal_with_a_cause_ticks_its_system_next_second},
            {"a_refused_routed_input_ticks_its_system", t_a_refused_routed_input_ticks_its_system},
            {"a_refusal_routed_back_without_a_cause_ticks_nothing", t_a_refusal_routed_back_without_a_cause_ticks_nothing},
            {"a_refusal_of_a_system_without_bindings_ticks_nothing",
             t_a_refusal_of_a_system_without_bindings_ticks_nothing},
            {"a_refused_tick_step_ticks_again_each_second", t_a_refused_tick_step_ticks_again_each_second},
            {"a_refused_start_step_is_served_by_the_first_tick", t_a_refused_start_step_is_served_by_the_first_tick})
