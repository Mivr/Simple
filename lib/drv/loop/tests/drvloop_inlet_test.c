#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static drv_inlet inlet;
static _Alignas(8) unsigned char room[FAKE_HOLD_BYTES];

static bool open_with_inlet(uint32_t capacity) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    inlet = (drv_inlet){.host = &loop_fx_host, .bytes = room, .capacity = capacity};
    return fx_open();
}

static drv_push_rc push_calm(uint32_t act, uint64_t value) {
    fixture_ask ask;
    evhost_input input = fx_input(CALM, act, value, &ask);
    return drv_inlet_push(&inlet, &input);
}

static evhost_rc run_to_idle(void) {
    evhost_rc result;
    do {
        result = evhost_run(&loop_fx_host, NULL);
    } while (result == EVHOST_OK);
    return result;
}

static void t_an_input_the_host_takes_is_pushed(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 3), DRV_PUSHED);
    CHECK(test, !drv_inlet_holding(&inlet));
    CHECK_EQ_I64(test, run_to_idle(), EVHOST_IDLE);
    CHECK_EQ_U64(test, fixture_calm.ask_sum, 3);
}

static void t_a_full_inbox_holds_the_input_and_retry_keeps_the_order(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_calm(ACT_LEFT, value), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_LEFT, 5), DRV_HELD);
    CHECK(test, drv_inlet_holding(&inlet));
    CHECK_EQ_U64(test, inlet.held_len, sizeof(fixture_ask));
    CHECK_EQ_U64(test, inlet.held_system, CALM);
    CHECK_EQ_U64(test, inlet.held_kind, CALM_ASK);
    CHECK_EQ_I64(test, drv_inlet_retry(&inlet), DRV_HELD);
    CHECK_EQ_I64(test, run_to_idle(), EVHOST_IDLE);
    CHECK_EQ_I64(test, drv_inlet_retry(&inlet), DRV_PUSHED);
    CHECK(test, !drv_inlet_holding(&inlet));
    CHECK_EQ_I64(test, run_to_idle(), EVHOST_IDLE);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 5);
    for (uint32_t index = 0; index < 5; index++) CHECK_EQ_U64(test, fake_drivers[0].seen[index].value, index + 1u);
    CHECK_EQ_I64(test, drv_inlet_retry(&inlet), DRV_PUSHED);
}

static void t_a_push_while_holding_stops_the_host(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_calm(ACT_QUIET, value), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 5), DRV_HELD);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 6), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK(test, drv_inlet_holding(&inlet));
}

static void t_a_full_push_larger_than_the_buffer_stops_the_host(ctest_t *test) {
    CHECK(test, open_with_inlet(sizeof(fixture_ask) - 1u));
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_calm(ACT_QUIET, value), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 5), DRV_STOPPED);
    CHECK(test, !drv_inlet_holding(&inlet));
    CHECK(test, !evhost_is_open(&loop_fx_host));
}

static void t_a_full_push_of_exactly_the_buffer_is_held(ctest_t *test) {
    CHECK(test, open_with_inlet(sizeof(fixture_ask)));
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_calm(ACT_QUIET, value), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 5), DRV_HELD);
    CHECK(test, evhost_is_open(&loop_fx_host));
}

static void t_a_bad_input_is_a_defect_that_stops_the_host(ctest_t *test) {
    fixture_ask ask;
    evhost_input input;
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    CHECK_EQ_I64(test, push_calm(ACT_HIGH + 1u, 1), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    input = fx_input(CALM, ACT_QUIET, 1, &ask);
    input.kind = CALM_DONE;
    CHECK_EQ_I64(test, drv_inlet_push(&inlet, &input), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    input.system = FIXTURE_SYSTEMS;
    CHECK_EQ_I64(test, drv_inlet_push(&inlet, &input), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
}

static void t_a_push_to_a_closed_host_is_stopped(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    evhost_close(&loop_fx_host);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 1), DRV_STOPPED);
    CHECK(test, !drv_inlet_holding(&inlet));
}

static void t_a_held_input_whose_host_closed_stays_held(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    for (uint64_t value = 1; value <= FIXTURE_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_calm(ACT_QUIET, value), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 5), DRV_HELD);
    evhost_close(&loop_fx_host);
    CHECK_EQ_I64(test, drv_inlet_retry(&inlet), DRV_STOPPED);
    CHECK(test, drv_inlet_holding(&inlet));
}

static void t_an_inlet_without_a_host_is_stopped(ctest_t *test) {
    fixture_ask ask;
    evhost_input input = fx_input(CALM, ACT_QUIET, 1, &ask);
    drv_inlet empty;
    memset(&empty, 0, sizeof empty);
    CHECK_EQ_I64(test, drv_inlet_push(NULL, &input), DRV_STOPPED);
    CHECK_EQ_I64(test, drv_inlet_push(&empty, &input), DRV_STOPPED);
    CHECK_EQ_I64(test, drv_inlet_retry(NULL), DRV_STOPPED);
    CHECK_EQ_I64(test, drv_inlet_retry(&empty), DRV_STOPPED);
    CHECK(test, !drv_inlet_holding(NULL));
    CHECK(test, !drv_inlet_holding(&empty));
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    CHECK_EQ_I64(test, drv_inlet_push(&inlet, NULL), DRV_STOPPED);
    CHECK(test, !evhost_is_open(&loop_fx_host));
}

static void t_the_inlet_keeps_the_result_of_its_last_push(ctest_t *test) {
    CHECK(test, open_with_inlet(FAKE_HOLD_BYTES));
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 1), DRV_PUSHED);
    CHECK_EQ_I64(test, inlet.last_rc, EVHOST_OK);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 2), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 3), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 4), DRV_PUSHED);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 5), DRV_HELD);
    CHECK_EQ_I64(test, inlet.last_rc, EVHOST_FULL);
    CHECK_EQ_I64(test, push_calm(ACT_QUIET, 6), DRV_STOPPED);
    CHECK_EQ_I64(test, inlet.last_rc, EVHOST_ARG);
}

CTEST_SUITE("drvloop_inlet", {"an_input_the_host_takes_is_pushed", t_an_input_the_host_takes_is_pushed},
            {"a_full_inbox_holds_the_input_and_retry_keeps_the_order",
             t_a_full_inbox_holds_the_input_and_retry_keeps_the_order},
            {"a_push_while_holding_stops_the_host", t_a_push_while_holding_stops_the_host},
            {"a_full_push_larger_than_the_buffer_stops_the_host", t_a_full_push_larger_than_the_buffer_stops_the_host},
            {"a_full_push_of_exactly_the_buffer_is_held", t_a_full_push_of_exactly_the_buffer_is_held},
            {"a_bad_input_is_a_defect_that_stops_the_host", t_a_bad_input_is_a_defect_that_stops_the_host},
            {"a_push_to_a_closed_host_is_stopped", t_a_push_to_a_closed_host_is_stopped},
            {"a_held_input_whose_host_closed_stays_held", t_a_held_input_whose_host_closed_stays_held},
            {"an_inlet_without_a_host_is_stopped", t_an_inlet_without_a_host_is_stopped},
            {"the_inlet_keeps_the_result_of_its_last_push", t_the_inlet_keeps_the_result_of_its_last_push})
