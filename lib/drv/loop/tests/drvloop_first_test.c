#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

enum { FIRST_HOLDS = 1u, SECOND_HOLDS = 2u, HOOK_LOG = 8 };

static uint32_t tick_inbox_at_first_turn[HOOK_LOG];
static uint32_t hook_calls;

static void record_tick_inbox(void) {
    if (hook_calls < HOOK_LOG) tick_inbox_at_first_turn[hook_calls] = (uint32_t)evinbox_count(&loop_fx_host.inboxes[TOCK]);
    hook_calls++;
}

static bool open_ring(uint8_t ring_driver, uint8_t first_holder) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    fx_ring_to(ring_driver);
    fake_drivers[0].offer_first = first_holder == 0;
    fake_drivers[1].offer_first = true;
    return fx_open();
}

static void script_two_rings(fake_driver *holder) {
    fake_script(holder, LONE, ACT_LEFT, 1);
    fake_script(holder, LONE, ACT_LEFT, 2);
}

static void t_the_first_driver_turns_first(ctest_t *test) {
    CHECK(test, open_ring(1, 0));
    fake_drivers[0].spend_ms = 5;
    for (uint32_t turn = 0; turn < 3; turn++) CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, turn_log_count, 6);
    for (uint32_t index = 0; index < turn_log_count; index++) CHECK_EQ_U64(test, turn_log[index], index % 2u);
    CHECK_EQ_U64(test, fake_drivers[0].turns[0].away_ms, 0);
    CHECK_EQ_U64(test, fake_drivers[1].turns[0].away_ms, 0);
}

static void t_its_held_input_is_offered_before_any_take(ctest_t *test) {
    CHECK(test, open_ring(1, 0));
    script_two_rings(&fake_drivers[0]);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, take_log_count > 0);
    CHECK_EQ_U64(test, take_log[0], 1);
    CHECK_EQ_U64(test, take_held_log[0] & FIRST_HOLDS, 0);
    CHECK_EQ_U64(test, fake_drivers[0].script_next, 2);
    CHECK_EQ_U64(test, first_unoffered, 0);
    CHECK_EQ_U64(test, take_log_count, 2);
}

static void t_a_first_driver_without_an_inlet_is_not_offered(ctest_t *test) {
    CHECK(test, open_ring(1, 1));
    script_two_rings(&fake_drivers[0]);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, take_log_count > 0);
    CHECK_EQ_U64(test, take_held_log[0] & FIRST_HOLDS, FIRST_HOLDS);
}

static void t_a_held_input_of_another_driver_is_not_offered_first(ctest_t *test) {
    CHECK(test, open_ring(0, 0));
    script_two_rings(&fake_drivers[1]);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK(test, take_log_count > 0);
    CHECK_EQ_U64(test, take_log[0], 0);
    CHECK_EQ_U64(test, take_held_log[0] & SECOND_HOLDS, SECOND_HOLDS);
}

static void t_the_tick_part_still_runs_before_the_first_driver(ctest_t *test) {
    loop_fx_reset();
    fake_drivers[0].offer_first = true;
    fake_turn_hook = record_tick_inbox;
    hook_calls = 0;
    CHECK(test, fx_open());
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, hook_calls, 1);
    CHECK_EQ_U64(test, tick_inbox_at_first_turn[0], 1);
    CHECK_EQ_U64(test, fixture_tock.ticks, 1);
}

CTEST_SUITE("drvloop_first",
            {"the_first_driver_turns_first", t_the_first_driver_turns_first},
            {"its_held_input_is_offered_before_any_take", t_its_held_input_is_offered_before_any_take},
            {"a_first_driver_without_an_inlet_is_not_offered", t_a_first_driver_without_an_inlet_is_not_offered},
            {"a_held_input_of_another_driver_is_not_offered_first", t_a_held_input_of_another_driver_is_not_offered_first},
            {"the_tick_part_still_runs_before_the_first_driver", t_the_tick_part_still_runs_before_the_first_driver})
