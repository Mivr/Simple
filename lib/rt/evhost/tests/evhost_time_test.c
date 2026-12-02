#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

static evhost_config config;
static ports_wall_time_t fixed_wall;

static int64_t wall_us(int64_t seconds, int64_t milliseconds) {
    return seconds * 1000000 + milliseconds * 1000;
}

static const kit_record *last_of(uint32_t count, uint16_t system, uint16_t kind) {
    const kit_record *found = NULL;
    for (uint32_t index = 0; index < count; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        if (stepped && record->system == system && record->kind == kind) found = record;
    }
    return found;
}

static int64_t time_of(uint16_t system, uint16_t kind) {
    const kit_record *record = last_of(kit_walk(), system, kind);
    return record == NULL ? 0 : record->time_us;
}

static void t_time_driver_step_and_started_carry_the_wall_clock(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, EV_KIND_STARTED), wall_us(KIT_WALL_SECONDS, KIT_WALL_MS));
    CHECK_EQ_I64(test, time_of(BACK, EV_KIND_STARTED), wall_us(KIT_WALL_SECONDS, KIT_WALL_MS));
    simclock_advance(&kit_clock, 1500);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    simclock_advance(&kit_clock, 250);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), wall_us(KIT_WALL_SECONDS + 2, 0));
    CHECK_EQ_I64(test, time_of(FRONT, DESK_REPLY), wall_us(KIT_WALL_SECONDS + 2, 0));
}

static void t_time_routed_step_carries_the_origin_stamp(ctest_t *test) {
    int64_t origin;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(7, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    origin = time_of(FRONT, DESK_ORDER);
    simclock_advance(&kit_clock, 5000);
    CHECK_EQ_I64(test, kit_job(8), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_I64(test, origin, wall_us(KIT_WALL_SECONDS, KIT_WALL_MS));
    CHECK_EQ_I64(test, time_of(BACK, BACK_ORDER), origin);
    CHECK_EQ_I64(test, time_of(BACK, WORK_JOB), wall_us(KIT_WALL_SECONDS + 5, KIT_WALL_MS));
    CHECK_EQ_I64(test, last_of(kit_walk(), FRONT, FRONT_DONE)->time_us, origin);
}

static void t_time_routed_reply_keeps_the_ask_stamp_through_both_systems(ctest_t *test) {
    uint32_t count;
    int64_t ask;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    simclock_advance(&kit_clock, 3000);
    CHECK_EQ_I64(test, kit_ask(4, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    ask = time_of(FRONT, DESK_ASK);
    simclock_advance(&kit_clock, 3000);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    count = kit_walk();
    CHECK_EQ_I64(test, last_of(count, BACK, WORK_DONE)->time_us, ask);
    CHECK_EQ_I64(test, last_of(count, FRONT, FRONT_DONE)->time_us, ask);
    CHECK_EQ_I64(test, last_of(count, FRONT, DESK_REPLY)->time_us, ask);
}

static void t_time_is_unknown_when_the_clock_is_unsynced(ctest_t *test) {
    kit_reset();
    simclock_init(&kit_clock, 1);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, EV_KIND_STARTED), INT64_MIN);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), INT64_MIN);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_REPLY), INT64_MIN);
}

static void t_time_is_unknown_on_overflow_and_known_at_the_edge(ctest_t *test) {
    kit_reset();
    simclock_wall_set(&kit_clock, 9223372036853, 999);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, EV_KIND_STARTED), wall_us(9223372036853, 999));
    simclock_wall_set(&kit_clock, 9223372036854, 0);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), INT64_MIN);
    simclock_wall_set(&kit_clock, -9223372036854, 0);
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), INT64_MIN);
    simclock_wall_set(&kit_clock, -9223372036853, 0);
    CHECK_EQ_I64(test, kit_ask(3, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), wall_us(-9223372036853, 0));
}

static ports_wall_err_t fixed_now(void *context, ports_wall_time_t *out) {
    (void)context;
    *out = fixed_wall;
    return PORTS_WALL_OK;
}

static const ports_wall_ops_t fixed_ops = {.now_utc = fixed_now};

static void t_time_is_unknown_for_milliseconds_past_999(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_application);
    config.wall = (ports_wall_t){.ops = &fixed_ops, .ctx = NULL};
    fixed_wall = (ports_wall_time_t){.sec = 10, .ms = 1000};
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, EV_KIND_STARTED), INT64_MIN);
    fixed_wall.ms = 999;
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, time_of(FRONT, DESK_ASK), wall_us(10, 999));
}

static void t_time_redelivery_carries_the_stored_stamp(ctest_t *test) {
    int64_t stamp;
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    stamp = kit_outlet.seen[0].time_us;
    evhost_close(&kit_host);
    simclock_advance(&kit_clock, 60000);
    kit_clear_outlet();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, kit_outlet.seen[0].again);
    CHECK_EQ_I64(test, kit_outlet.seen[0].time_us, stamp);
}

CTEST_SUITE("evhost_time",
            {"time_driver_step_and_started_carry_the_wall_clock",
             t_time_driver_step_and_started_carry_the_wall_clock},
            {"time_routed_step_carries_the_origin_stamp", t_time_routed_step_carries_the_origin_stamp},
            {"time_routed_reply_keeps_the_ask_stamp_through_both_systems",
             t_time_routed_reply_keeps_the_ask_stamp_through_both_systems},
            {"time_is_unknown_when_the_clock_is_unsynced", t_time_is_unknown_when_the_clock_is_unsynced},
            {"time_is_unknown_on_overflow_and_known_at_the_edge", t_time_is_unknown_on_overflow_and_known_at_the_edge},
            {"time_is_unknown_for_milliseconds_past_999", t_time_is_unknown_for_milliseconds_past_999},
            {"time_redelivery_carries_the_stored_stamp", t_time_redelivery_carries_the_stored_stamp})
