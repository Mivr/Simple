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

static void check_tick(ctest_t *test, const clock_tick *tick, clock_tick expected) {
    CHECK_EQ_U64(test, tick->missed, expected.missed);
    CHECK_EQ_U64(test, tick->at_s, expected.at_s);
    CHECK_EQ_U64(test, tick->asked_s, expected.asked_s);
    CHECK_EQ_U64(test, tick->reserved, 0);
}

static void t_no_tick_without_a_due(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(20);
    CHECK_EQ_U64(test, kit_tick_count, 0);
    for (uint16_t binding = 0; binding < KIT_BINDINGS; binding++) {
        CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, binding), 0);
        CHECK_EQ_U64(test, kit_tallies[binding].ticks, 0);
    }
    CHECK_EQ_U64(test, kit_tallies[BEAT].starts, 1);
}

static void t_a_wake_from_a_tick_counts_from_that_tick(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 2, 0)));
    seconds_pass(4);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    check_tick(test, kit_tick_at(BEAT, 0), (clock_tick){.missed = 1, .at_s = 2, .asked_s = 2});
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 3, 2)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 5);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 2);
    check_tick(test, kit_tick_at(BEAT, 1), (clock_tick){.missed = 2, .at_s = 5, .asked_s = 5});
    CHECK_EQ_U64(test, drvclock_last(&clock_kit_clock, BEAT), 5);
}

static void t_a_tick_step_wake_chains_from_its_at_s(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    kit_drum_every_s = 3;
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 2, 0)));
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 3);
    seconds_pass(9);
    CHECK_EQ_U64(test, kit_ticks_of(DRUM), 3);
    check_tick(test, kit_tick_at(DRUM, 0), (clock_tick){.missed = 2, .at_s = 3, .asked_s = 3});
    check_tick(test, kit_tick_at(DRUM, 1), (clock_tick){.missed = 2, .at_s = 6, .asked_s = 6});
    check_tick(test, kit_tick_at(DRUM, 2), (clock_tick){.missed = 2, .at_s = 9, .asked_s = 9});
    CHECK_EQ_U64(test, kit_tallies[DRUM].wakes, 4);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 12);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 0);
}

static void t_the_least_due_wins_and_a_tick_clears_it(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 5, 0)));
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 3, 0)));
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 7, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 3);
    seconds_pass(2);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 0);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    check_tick(test, kit_tick_at(BEAT, 0), (clock_tick){.missed = 2, .at_s = 3, .asked_s = 3});
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    seconds_pass(10);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, kit_tick_count, 1);
}

static void t_a_start_wake_is_served_by_the_first_tick(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    kit_advance(2500);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 4, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 4);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, clock_kit_clock.origin_ms, KIT_MONO_START + 2500);
    CHECK(test, kit_first_ticks_seen());
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    seconds_pass(5);
    CHECK_EQ_U64(test, kit_tick_count, 0);
}

static void t_a_wake_posted_in_a_step_is_due_from_its_delivery(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    kit_advance(1700);
    CHECK_EQ_I64(test, kit_push(SOLO, ACT_WAKE, 2), EVHOST_OK);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_tallies[HORN].wakes, 1);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 3);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 0);
    kit_advance(300);
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK_EQ_U64(test, kit_ticks_of(HORN), 1);
    check_tick(test, kit_tick_at(HORN, 0), (clock_tick){.missed = 2, .at_s = 3, .asked_s = 3});
}

static void t_again_wakes_and_refusals_are_ignored(ctest_t *test) {
    evhost_delivery wake;
    evhost_delivery refusal;
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    wake = kit_wake(BAND, BEAT_WAKE, 1, 0);
    wake.again = true;
    refusal = clock_kit_refusal(SOLO, 40, SOLO);
    refusal.again = true;
    CHECK(test, kit_take(wake));
    CHECK(test, kit_take(refusal));
    wake.head.kind = 77;
    CHECK(test, kit_take(wake));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 0);
    seconds_pass(5);
    CHECK_EQ_U64(test, kit_tick_count, 0);
}

static void t_a_from_s_above_the_second_counts_as_0(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(4);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 2, 5)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 6);
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, 2, 4)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), 6);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, 2, 1)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), 3);
}

static void t_an_after_s_of_0_counts_as_1_and_sums_saturate(ctest_t *test) {
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK_EQ_I64(test, clock_kit_turn(), DRVLOOP_OK);
    CHECK(test, kit_first_ticks_seen());
    seconds_pass(2);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 0, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 3);
    CHECK(test, kit_take(kit_wake(BAND, DRUM_WAKE, UINT32_MAX, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, DRUM), UINT32_MAX);
    CHECK(test, kit_take(kit_wake(SOLO, HORN_WAKE, UINT32_MAX - 1u, 2)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, HORN), UINT32_MAX);
    seconds_pass(1);
    CHECK_EQ_U64(test, kit_ticks_of(BEAT), 1);
    CHECK_EQ_U64(test, kit_tick_count, 1);
}

static void t_a_wake_of_no_binding_or_of_a_wrong_size_is_refused(ctest_t *test) {
    evhost_delivery wake;
    clock_kit_reset();
    CHECK(test, clock_kit_open());
    CHECK(test, !kit_take(kit_wake(BAND, HORN_ASK + 7, 1, 0)));
    CHECK(test, !kit_take(kit_wake(SOLO, DRUM_WAKE, 1, 0)));
    CHECK(test, !kit_take(kit_wake(CALM, BEAT_WAKE, 1, 0)));
    wake = kit_wake(BAND, BEAT_WAKE, 1, 0);
    wake.head.len = CLOCK_WAKE_BYTES + 8u;
    CHECK(test, !kit_take(wake));
    wake.head.len = CLOCK_WAKE_BYTES;
    wake.payload = NULL;
    CHECK(test, !kit_take(wake));
    CHECK(test, !kit_take(kit_wake(BAND, EV_KIND_STARTED, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 0);
    CHECK(test, kit_take(kit_wake(BAND, BEAT_WAKE, 1, 0)));
    CHECK_EQ_U64(test, drvclock_due(&clock_kit_clock, BEAT), 1);
}

CTEST_SUITE("drvclock_wake", {"no_tick_without_a_due", t_no_tick_without_a_due},
            {"a_wake_from_a_tick_counts_from_that_tick", t_a_wake_from_a_tick_counts_from_that_tick},
            {"a_tick_step_wake_chains_from_its_at_s", t_a_tick_step_wake_chains_from_its_at_s},
            {"the_least_due_wins_and_a_tick_clears_it", t_the_least_due_wins_and_a_tick_clears_it},
            {"a_start_wake_is_served_by_the_first_tick", t_a_start_wake_is_served_by_the_first_tick},
            {"a_wake_posted_in_a_step_is_due_from_its_delivery", t_a_wake_posted_in_a_step_is_due_from_its_delivery},
            {"again_wakes_and_refusals_are_ignored", t_again_wakes_and_refusals_are_ignored},
            {"a_from_s_above_the_second_counts_as_0", t_a_from_s_above_the_second_counts_as_0},
            {"an_after_s_of_0_counts_as_1_and_sums_saturate", t_an_after_s_of_0_counts_as_1_and_sums_saturate},
            {"a_wake_of_no_binding_or_of_a_wrong_size_is_refused",
             t_a_wake_of_no_binding_or_of_a_wrong_size_is_refused})
