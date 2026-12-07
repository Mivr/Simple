#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/clock/tests/kit.h"

static drvclock_binding rows[DRVCLOCK_BINDINGS + 1];
static drvclock subject;

static drvclock_config good_config(uint16_t count) {
    for (uint16_t index = 0; index <= DRVCLOCK_BINDINGS; index++) {
        uint16_t scope = (uint16_t)(1u + index % 4u);
        rows[index] = (drvclock_binding){.system = (uint16_t)(index / 4u),
                                         .tick_kind = (uint16_t)(scope * EV_SCOPE_KINDS),
                                         .wake_kind = (uint16_t)(scope * EV_SCOPE_KINDS + 1u)};
    }
    return (drvclock_config){.host = &clock_kit_host, .mono = kit_mono_port(), .bindings = rows, .binding_count = count,
                             .mode = DRVCLOCK_ASKED};
}

static bool refused_and_zeroed(const drvclock_config *config) {
    drv port;
    evhost_delivery wake = kit_wake(0, EV_SCOPE_KINDS + 1u, 1, 0);
    memset(&subject, 0x5A, sizeof subject);
    if (drvclock_init(&subject, config)) return false;
    port = drvclock_driver(&subject);
    if (subject.config.host != NULL || subject.config.binding_count != 0) return false;
    if (port.take(port.self, &wake) || port.idle_ms(port.self) != UINT32_MAX) return false;
    port.turn(port.self, &(drv_turn){0});
    return !subject.started && drvclock_due(&subject, 0) == 0 && !drvclock_holding(&subject, 0);
}

static void t_a_config_without_its_ports_is_refused(ctest_t *test) {
    drvclock_config config = good_config(1);
    CHECK(test, !drvclock_init(NULL, &config));
    CHECK(test, refused_and_zeroed(NULL));
    config.host = NULL;
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(1);
    config.mono.ops = NULL;
    CHECK(test, refused_and_zeroed(&config));
    config.mono = (ports_clock_t){.ops = &(ports_clock_ops_t){.now_ms = NULL}, .ctx = NULL};
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(1);
    config.mode = DRVCLOCK_ASKED + 1u;
    CHECK(test, refused_and_zeroed(&config));
    config.mode = DRVCLOCK_DENSE;
    CHECK(test, drvclock_init(&subject, &config));
}

static void t_sixteen_bindings_are_accepted_and_seventeen_refused(ctest_t *test) {
    drvclock_config config = good_config(DRVCLOCK_BINDINGS);
    CHECK(test, drvclock_init(&subject, &config));
    CHECK_EQ_U64(test, subject.config.binding_count, DRVCLOCK_BINDINGS);
    CHECK(test, subject.config.bindings == subject.bindings);
    CHECK_EQ_U64(test, subject.bindings[15].tick_kind, 4u * EV_SCOPE_KINDS);
    config = good_config(DRVCLOCK_BINDINGS + 1u);
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(0);
    CHECK(test, drvclock_init(&subject, &config));
    config = good_config(2);
    config.bindings = NULL;
    CHECK(test, refused_and_zeroed(&config));
    config.binding_count = 0;
    CHECK(test, drvclock_init(&subject, &config));
}

static void t_a_binding_with_a_bad_system_or_kind_is_refused(ctest_t *test) {
    drvclock_config config = good_config(3);
    rows[1].system = EV_MAX_SYSTEMS;
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[2].tick_kind = EV_KIND_STEP_REFUSED;
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[2].tick_kind = (uint16_t)(EV_SCOPE_KINDS - 1u);
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[0].wake_kind = rows[0].tick_kind;
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[0].wake_kind = (uint16_t)(rows[0].tick_kind + EV_SCOPE_KINDS);
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[0].wake_kind = 0;
    CHECK(test, drvclock_init(&subject, &config));
}

static void t_a_binding_given_twice_is_refused(ctest_t *test) {
    drvclock_config config = good_config(3);
    rows[2] = rows[0];
    rows[2].wake_kind = (uint16_t)(rows[0].tick_kind + 7u);
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[2].system = rows[0].system;
    rows[2].tick_kind = (uint16_t)(rows[0].tick_kind + 9u);
    rows[2].wake_kind = rows[0].wake_kind;
    CHECK(test, refused_and_zeroed(&config));
    config = good_config(3);
    rows[2] = rows[0];
    rows[2].system = 3;
    CHECK(test, drvclock_init(&subject, &config));
    config = good_config(3);
    rows[0].wake_kind = 0;
    rows[1] = (drvclock_binding){.system = rows[0].system, .tick_kind = (uint16_t)(rows[0].tick_kind + 2u),
                                  .wake_kind = 0};
    CHECK(test, drvclock_init(&subject, &config));
}

static void t_the_driver_has_every_function_and_its_inlet(ctest_t *test) {
    drvclock_config config = good_config(2);
    drv port;
    CHECK(test, drvclock_init(&subject, &config));
    port = drvclock_driver(&subject);
    CHECK(test, port.self == &subject);
    CHECK(test, port.take == drvclock_driver(NULL).take);
    CHECK(test, port.idle_ms != NULL && port.turn != NULL && port.busy != NULL);
    CHECK(test, !port.busy(port.self));
}

static void t_the_inlet_is_the_drivers_own_tick_buffer(ctest_t *test) {
    drvclock_config config = good_config(2);
    drv port;
    CHECK(test, drvclock_init(&subject, &config));
    port = drvclock_driver(&subject);
    CHECK(test, port.inlet == &subject.inlet);
    CHECK(test, subject.inlet.host == &clock_kit_host);
    CHECK(test, subject.inlet.bytes == subject.held);
    CHECK_EQ_U64(test, subject.inlet.capacity, CLOCK_TICK_BYTES);
    CHECK_EQ_U64(test, sizeof(drvclock), 496);
    CHECK_EQ_U64(test, sizeof(drvclock_binding) + sizeof(drvclock_state), 24);
    CHECK(test, !subject.inlet.holding);
    CHECK_EQ_U64(test, subject.front, DRVCLOCK_NO_BINDING);
}

static void t_a_driver_of_null_refuses_every_call(ctest_t *test) {
    drv port = drvclock_driver(NULL);
    CHECK(test, port.self == NULL);
    CHECK(test, port.inlet == NULL);
    CHECK(test, !port.take(NULL, NULL));
    CHECK_EQ_U64(test, port.idle_ms(NULL), UINT32_MAX);
    port.turn(NULL, NULL);
    CHECK(test, !port.busy(NULL));
}

static void t_the_accessors_answer_0_outside_the_bindings(ctest_t *test) {
    drvclock_config config = good_config(2);
    CHECK(test, drvclock_init(&subject, &config));
    subject.states[1] = (drvclock_state){.due_s = 7, .last_s = 4, .asked_s = 5, .holding = true, .ticked = true};
    CHECK_EQ_U64(test, drvclock_due(&subject, 1), 7);
    CHECK_EQ_U64(test, drvclock_last(&subject, 1), 4);
    CHECK(test, drvclock_holding(&subject, 1));
    subject.states[2] = subject.states[1];
    CHECK_EQ_U64(test, drvclock_due(&subject, 2), 0);
    CHECK_EQ_U64(test, drvclock_last(&subject, 2), 0);
    CHECK(test, !drvclock_holding(&subject, 2));
    CHECK_EQ_U64(test, drvclock_due(NULL, 0), 0);
    CHECK_EQ_U64(test, drvclock_last(NULL, 0), 0);
    CHECK(test, !drvclock_holding(NULL, 0));
}

static void t_a_delivery_to_a_driver_never_initialised_is_refused(ctest_t *test) {
    drv port;
    evhost_delivery refusal = clock_kit_refusal(0, 5, 0);
    memset(&subject, 0, sizeof subject);
    port = drvclock_driver(&subject);
    CHECK(test, !port.take(port.self, &refusal));
    CHECK(test, !port.take(port.self, NULL));
    port.turn(port.self, NULL);
    CHECK(test, !subject.started);
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
}

CTEST_SUITE("drvclock_init", {"a_config_without_its_ports_is_refused", t_a_config_without_its_ports_is_refused},
            {"sixteen_bindings_are_accepted_and_seventeen_refused",
             t_sixteen_bindings_are_accepted_and_seventeen_refused},
            {"a_binding_with_a_bad_system_or_kind_is_refused", t_a_binding_with_a_bad_system_or_kind_is_refused},
            {"a_binding_given_twice_is_refused", t_a_binding_given_twice_is_refused},
            {"the_driver_has_every_function_and_its_inlet", t_the_driver_has_every_function_and_its_inlet},
            {"the_inlet_is_the_drivers_own_tick_buffer", t_the_inlet_is_the_drivers_own_tick_buffer},
            {"a_driver_of_null_refuses_every_call", t_a_driver_of_null_refuses_every_call},
            {"the_accessors_answer_0_outside_the_bindings", t_the_accessors_answer_0_outside_the_bindings},
            {"a_delivery_to_a_driver_never_initialised_is_refused",
             t_a_delivery_to_a_driver_never_initialised_is_refused})
