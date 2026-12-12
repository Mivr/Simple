#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture_beat.h"

enum { READINGS = 64, SECOND_MS = 1000, WAKE_AFTER_S = 30 };

static const uint32_t STEPS_MS[] = {0, 400, 700, 1300, 2500, 999, 1, 3000, 10000, 250, 1000, 1999};
static const char REQUEST[] = "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";

static uint64_t readings[READINGS];
static clock_tick expected[READINGS];
static uint32_t reading_count;
static uint32_t due_seen;

static uint64_t now_ms(void) {
    ports_clock_t port = simclock_port(&fx_clock);
    return port.ops->now_ms(port.ctx);
}

static void step_and_read(uint32_t turn) {
    simclock_advance(&fx_clock, STEPS_MS[turn % (sizeof STEPS_MS / sizeof STEPS_MS[0])]);
    if (fx_turns_left == 0 || reading_count >= READINGS) return;
    readings[reading_count] = now_ms();
    reading_count++;
}

static void watch_due(uint32_t turn) {
    uint32_t due = drvclock_due(&fx_memory.clock, 0);
    (void)turn;
    if (due != 0) due_seen = due;
}

static void start_beat(void) {
    root_fx_reset();
    beat_use();
    reading_count = 0;
    due_seen = 0;
}

static uint32_t today(uint32_t most) {
    int64_t next = -1;
    uint32_t count = 0;
    for (uint32_t index = 0; index < reading_count && count < most; index++) {
        int64_t reading = (int64_t)readings[index];
        int64_t due;
        if (next < 0) next = reading;
        if (reading < next) continue;
        due = (reading - next) / SECOND_MS + 1;
        next += due * SECOND_MS;
        expected[count] = (clock_tick){.missed = (uint32_t)(due - 1)};
        count++;
    }
    return count;
}

static void t_dense_ticks_match_today_but_at_s_and_asked_s(ctest_t *test) {
    uint32_t counted = 0;
    uint32_t count;
    start_beat();
    fx_on_turn = step_and_read;
    CHECK_EQ_I64(test, fx_serve(24), ROOT_EXIT_OK);
    count = today(READINGS);
    CHECK(test, count > 8);
    CHECK_EQ_U64(test, beat_front.log.count, count);
    for (uint32_t index = 0; index < count && index < beat_front.log.count; index++) {
        const clock_tick *tick = &beat_front.log.ticks[index];
        counted += 1u + expected[index].missed;
        CHECK_EQ_U64(test, tick->missed, expected[index].missed);
        CHECK_EQ_U64(test, tick->at_s, counted - 1u);
        CHECK_EQ_U64(test, tick->asked_s, 0);
        CHECK_EQ_U64(test, tick->reserved, 0);
    }
}

static void t_the_clock_driver_turns_in_slot_0(ctest_t *test) {
    start_beat();
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, ROOT_SLOT_CLOCK, 0);
    CHECK(test, fx_memory.wiring.drivers[ROOT_SLOT_CLOCK].inlet == &fx_memory.clock.inlet);
    CHECK_EQ_U64(test, ROOT_SLOT_SOCKET, ROOT_SLOTS - 1u);
    CHECK_EQ_U64(test, fx_memory.loop.config.tick_count, 0);
    CHECK_EQ_U64(test, fx_memory.clock.config.binding_count, 1);
    CHECK_EQ_U64(test, fx_memory.clock.config.mode, DRVCLOCK_DENSE);
    CHECK_EQ_U64(test, fx_memory.clock.bindings[0].tick_kind, BEAT_TICK);
    CHECK_EQ_U64(test, fx_memory.clock.bindings[0].wake_kind, BEAT_WAKE);
    CHECK(test, beat_front.log.count > 0);
}

static void t_a_refusal_of_front_reaches_the_socket_and_the_clock(ctest_t *test) {
    start_beat();
    beat_refuses = true;
    beat_client(REQUEST);
    fx_on_turn = watch_due;
    CHECK_EQ_I64(test, fx_serve(12), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_SOCKET), 1);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_CLOCK), 1);
    CHECK(test, strncmp(beat_client_answer.text, "HTTP/1.1 500", strlen("HTTP/1.1 500")) == 0);
    CHECK(test, due_seen != 0);
}

static void t_a_refusal_without_the_clock_binding_reaches_only_the_socket(ctest_t *test) {
    start_beat();
    fx_config.binding_count--;
    beat_refuses = true;
    beat_client(REQUEST);
    fx_on_turn = watch_due;
    CHECK_EQ_I64(test, fx_serve(12), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(EV_KIND_STEP_REFUSED, ROOT_SLOT_CLOCK), 0);
    CHECK(test, strncmp(beat_client_answer.text, "HTTP/1.1 500", strlen("HTTP/1.1 500")) == 0);
    CHECK_EQ_U64(test, due_seen, 0);
}

static uint32_t first_second(void) {
    for (uint32_t index = 0; index < beat_front.log.count; index++) {
        if (beat_front.log.ticks[index].at_s != 0) return beat_front.log.ticks[index].at_s;
    }
    return 0;
}

static void t_a_wake_outlet_binds_to_the_clock(ctest_t *test) {
    start_beat();
    beat_wake_after = WAKE_AFTER_S;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, beat_bound(BEAT_WAKE, ROOT_SLOT_CLOCK), 1);
    CHECK(test, first_second() != 0);
    CHECK(test, drvclock_last(&fx_memory.clock, 0) < WAKE_AFTER_S);
    CHECK_EQ_U64(test, drvclock_due(&fx_memory.clock, 0), first_second() + WAKE_AFTER_S);
}

static void t_without_wakes_a_dense_clock_has_nothing_due(ctest_t *test) {
    start_beat();
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK(test, beat_front.log.count > 2);
    CHECK_EQ_U64(test, drvclock_due(&fx_memory.clock, 0), 0);
}

static void t_an_asked_clock_from_the_config_ticks_nothing_unasked(ctest_t *test) {
    start_beat();
    fx_config.clock_mode = DRVCLOCK_ASKED;
    beat_wake_after = WAKE_AFTER_S;
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.clock.config.mode, DRVCLOCK_ASKED);
    CHECK_EQ_U64(test, beat_front.log.count, 0);
    CHECK_EQ_U64(test, drvclock_last(&fx_memory.clock, 0), 0);
}

static void t_the_default_config_runs_the_clock_dense(ctest_t *test) {
    start_beat();
    CHECK_EQ_U64(test, fx_config.clock_mode, DRVCLOCK_DENSE);
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.clock.config.mode, DRVCLOCK_DENSE);
    CHECK(test, beat_front.log.count > 2);
}

static void t_a_clock_mode_the_driver_does_not_know_stops_the_start(ctest_t *test) {
    start_beat();
    fx_config.clock_mode = DRVCLOCK_ASKED + 1u;
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot start: the clock driver did not initialise"));
}

static void t_an_unbound_wake_outlet_stops_the_start(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_WAKE));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the outlet front 4097 has no driver"));
    CHECK(test, !fx_said("serving"));
    CHECK_EQ_U64(test, beat_front.log.count, 0);
}

static void t_a_wake_bound_to_another_driver_does_not_fit(ctest_t *test) {
    uint8_t drivers[] = {ROOT_DRIVER_DROP, ROOT_DRIVER_SOCKET, ROOT_DRIVER_CONSOLE};
    for (uint32_t index = 0; index < sizeof drivers; index++) {
        start_beat();
        fx_bindings[5].driver = drivers[index];
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        CHECK(test, fx_said_error("demo: the binding 0 4097 does not fit the application"));
        CHECK(test, !fx_data_has("events.raw"));
    }
}

static void t_a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start(ctest_t *test) {
    uint16_t kinds[] = {BEAT_CLOSED, BEAT_ISSUER, BEAT_RECEIVED, EV_KIND_STARTED, BEAT_TICK + 7u};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        char line[96];
        start_beat();
        fx_bindings[4].kind = kinds[index];
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        (void)snprintf(line, sizeof line, "demo: the binding 0 %u does not fit the application", (unsigned)kinds[index]);
        CHECK(test, fx_said_error(line));
        CHECK(test, !fx_data_has("events.raw"));
        CHECK_EQ_U64(test, beat_front.log.count, 0);
    }
}

static void t_a_wake_without_its_tick_does_not_fit(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_TICK));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the binding 0 4097 does not fit the application"));
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_a_refusal_to_the_clock_without_a_tick_does_not_fit(ctest_t *test) {
    start_beat();
    CHECK(test, fx_drop_binding(BEAT_WAKE));
    CHECK(test, fx_drop_binding(BEAT_TICK));
    CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: the binding 0 0 does not fit the application"));
    CHECK(test, !fx_data_has("events.raw"));
}

static void t_a_second_tick_or_wake_of_one_subsystem_does_not_fit(ctest_t *test) {
    uint16_t kinds[] = {BEAT_TICK, BEAT_WAKE};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        char line[96];
        start_beat();
        fx_bindings[fx_config.binding_count] = (root_binding){.system = FX_FRONT, .kind = kinds[index],
                                                              .driver = ROOT_DRIVER_CLOCK};
        fx_config.binding_count++;
        CHECK_EQ_I64(test, fx_serve(4), ROOT_EXIT_FAILED);
        (void)snprintf(line, sizeof line, "demo: the binding 0 %u does not fit the application", (unsigned)kinds[index]);
        CHECK(test, fx_said_error(line));
    }
}

CTEST_SUITE("root_clock",
            {"an_asked_clock_from_the_config_ticks_nothing_unasked", t_an_asked_clock_from_the_config_ticks_nothing_unasked},
            {"the_default_config_runs_the_clock_dense", t_the_default_config_runs_the_clock_dense},
            {"a_clock_mode_the_driver_does_not_know_stops_the_start", t_a_clock_mode_the_driver_does_not_know_stops_the_start},
            {"dense_ticks_match_today_but_at_s_and_asked_s", t_dense_ticks_match_today_but_at_s_and_asked_s},
            {"the_clock_driver_turns_in_slot_0", t_the_clock_driver_turns_in_slot_0},
            {"a_refusal_of_front_reaches_the_socket_and_the_clock", t_a_refusal_of_front_reaches_the_socket_and_the_clock},
            {"a_refusal_without_the_clock_binding_reaches_only_the_socket",
             t_a_refusal_without_the_clock_binding_reaches_only_the_socket},
            {"a_wake_outlet_binds_to_the_clock", t_a_wake_outlet_binds_to_the_clock},
            {"without_wakes_a_dense_clock_has_nothing_due", t_without_wakes_a_dense_clock_has_nothing_due},
            {"an_unbound_wake_outlet_stops_the_start", t_an_unbound_wake_outlet_stops_the_start},
            {"a_wake_bound_to_another_driver_does_not_fit", t_a_wake_bound_to_another_driver_does_not_fit},
            {"a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start",
             t_a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start},
            {"a_wake_without_its_tick_does_not_fit", t_a_wake_without_its_tick_does_not_fit},
            {"a_refusal_to_the_clock_without_a_tick_does_not_fit", t_a_refusal_to_the_clock_without_a_tick_does_not_fit},
            {"a_second_tick_or_wake_of_one_subsystem_does_not_fit", t_a_second_tick_or_wake_of_one_subsystem_does_not_fit})
