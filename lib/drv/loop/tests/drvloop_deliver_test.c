#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/loop/tests/fixture.h"

static fixture_note note = {.value = 77};

static bool open_quiet(void) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    return fx_open();
}

static evhost_delivery delivery_of(uint16_t system, uint16_t kind, uint64_t seq, bool again) {
    evhost_delivery delivery;
    memset(&delivery, 0, sizeof delivery);
    delivery.system = system;
    delivery.again = again;
    delivery.head.kind = kind;
    delivery.head.len = sizeof note;
    delivery.head.seq = seq;
    delivery.payload = (const unsigned char *)&note;
    return delivery;
}

static bool deliver(uint16_t system, uint16_t kind, uint64_t seq, bool again) {
    evhost_delivery delivery = delivery_of(system, kind, seq, again);
    return drvloop_deliver(&fx_loop, &delivery);
}

static void t_an_outlet_reaches_only_the_driver_bound_to_its_system_and_kind(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_BOTH, 1);
    fake_script(&fake_drivers[0], CALM, ACT_BOTH, 2);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], TOCK, TOCK_LEFT), 1);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[0], CALM, CALM_DONE), 1);
    CHECK_EQ_U64(test, fake_drivers[1].seen_count, 2);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], TOCK, TOCK_RIGHT), 1);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], CALM, CALM_NOTE), 1);
    CHECK_EQ_U64(test, TOCK_LEFT, CALM_NOTE);
    CHECK_EQ_U64(test, fake_drivers[0].seen[0].value, 1);
    CHECK_EQ_U64(test, fake_drivers[0].seen[1].value, 2);
}

static void t_an_outlet_with_no_binding_is_dropped_and_the_host_stays_open(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_LOST, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 0);
    CHECK_EQ_U64(test, fake_drivers[1].seen_count, 0);
    CHECK(test, evhost_is_open(&loop_fx_host));
    CHECK(test, deliver(TOCK, TOCK_LOST, 100, false));
    CHECK(test, deliver(ECHO, TOCK_LEFT, 100, false));
    CHECK_EQ_U64(test, take_log_count, 0);
}

static void t_a_refused_step_reaches_the_driver_bound_with_kind_zero(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_script(&fake_drivers[0], TOCK, ACT_REFUSE, 1);
    fake_script(&fake_drivers[0], CALM, ACT_REFUSE, 2);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_OK);
    CHECK_EQ_U64(test, fake_count(&fake_drivers[1], TOCK, EV_KIND_STEP_REFUSED), 1);
    CHECK_EQ_U64(test, fake_drivers[1].seen_count, 1);
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 0);
    CHECK(test, evhost_is_open(&loop_fx_host));
}

static void t_a_driver_that_refuses_a_delivery_closes_the_host(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[1].refuse_at = 1;
    fake_script(&fake_drivers[0], TOCK, ACT_RIGHT, 1);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_I64(test, fx_loop.host_rc, EVHOST_OUTLET);
    CHECK(test, !evhost_is_open(&loop_fx_host));
    CHECK(test, fx_loop.stopped);
    CHECK_EQ_I64(test, drvloop_turn(&fx_loop), DRVLOOP_HOST);
    CHECK_EQ_U64(test, turn_log_count, 2);
}

static void t_every_driver_bound_to_one_kind_takes_it_in_binding_order(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    fx_settings.bindings[0] = (drv_binding){.system = TOCK, .kind = TOCK_LEFT, .driver = 1};
    fx_settings.bindings[fx_settings.binding_count++] = (drv_binding){.system = TOCK, .kind = TOCK_LEFT, .driver = 0};
    CHECK(test, fx_open());
    CHECK(test, deliver(TOCK, TOCK_LEFT, 9, false));
    CHECK_EQ_U64(test, take_log_count, 2);
    CHECK_EQ_U64(test, take_log[0], 1);
    CHECK_EQ_U64(test, take_log[1], 0);
}

static void t_the_first_take_that_refuses_ends_the_delivery(ctest_t *test) {
    loop_fx_reset();
    fx_settings.tick_count = 0;
    fx_settings.bindings[fx_settings.binding_count++] = (drv_binding){.system = TOCK, .kind = TOCK_LEFT, .driver = 1};
    CHECK(test, fx_open());
    fake_drivers[0].refuse_at = 1;
    CHECK(test, !deliver(TOCK, TOCK_LEFT, 9, false));
    CHECK_EQ_U64(test, take_log_count, 1);
    CHECK_EQ_U64(test, fake_drivers[1].seen_count, 0);
}

static void t_a_second_delivery_of_one_seq_is_dropped_within_a_run(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, deliver(TOCK, TOCK_LEFT, 50, false));
    CHECK(test, deliver(TOCK, TOCK_LEFT, 50, false));
    CHECK(test, deliver(TOCK, TOCK_LEFT, 50, true));
    CHECK(test, deliver(TOCK, TOCK_LEFT, 49, false));
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 1);
    CHECK(test, deliver(CALM, CALM_DONE, 50, false));
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
    CHECK(test, deliver(TOCK, TOCK_LEFT, 51, true));
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 3);
    CHECK(test, fake_drivers[0].seen[2].again);
}

static void t_a_refused_delivery_is_offered_again(ctest_t *test) {
    CHECK(test, open_quiet());
    fake_drivers[0].refuse_at = 1;
    CHECK(test, !deliver(TOCK, TOCK_LEFT, 50, false));
    CHECK(test, deliver(TOCK, TOCK_LEFT, 50, false));
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
    CHECK(test, deliver(TOCK, TOCK_LEFT, 50, false));
    CHECK_EQ_U64(test, fake_drivers[0].seen_count, 2);
}

static void t_a_delivery_of_an_unknown_system_is_refused(ctest_t *test) {
    CHECK(test, open_quiet());
    CHECK(test, !deliver(EV_MAX_SYSTEMS, TOCK_LEFT, 1, false));
    CHECK(test, !drvloop_deliver(&fx_loop, NULL));
    CHECK(test, deliver(EV_MAX_SYSTEMS - 1, TOCK_LEFT, 1, false));
    CHECK_EQ_U64(test, take_log_count, 0);
}

CTEST_SUITE("drvloop_deliver",
            {"an_outlet_reaches_only_the_driver_bound_to_its_system_and_kind",
             t_an_outlet_reaches_only_the_driver_bound_to_its_system_and_kind},
            {"an_outlet_with_no_binding_is_dropped_and_the_host_stays_open",
             t_an_outlet_with_no_binding_is_dropped_and_the_host_stays_open},
            {"a_refused_step_reaches_the_driver_bound_with_kind_zero",
             t_a_refused_step_reaches_the_driver_bound_with_kind_zero},
            {"a_driver_that_refuses_a_delivery_closes_the_host", t_a_driver_that_refuses_a_delivery_closes_the_host},
            {"every_driver_bound_to_one_kind_takes_it_in_binding_order",
             t_every_driver_bound_to_one_kind_takes_it_in_binding_order},
            {"the_first_take_that_refuses_ends_the_delivery", t_the_first_take_that_refuses_ends_the_delivery},
            {"a_second_delivery_of_one_seq_is_dropped_within_a_run",
             t_a_second_delivery_of_one_seq_is_dropped_within_a_run},
            {"a_refused_delivery_is_offered_again", t_a_refused_delivery_is_offered_again},
            {"a_delivery_of_an_unknown_system_is_refused", t_a_delivery_of_an_unknown_system_is_refused})
