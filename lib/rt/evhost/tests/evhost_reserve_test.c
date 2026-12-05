#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

enum { BULK_BYTES_MOST = sizeof(wide_bulk) + BULK_TAIL_MAX, GROUP_ODD_BYTES = 7, FIRST_TAIL_FITS = 25248 };

static evhost_config config;
static _Alignas(8) unsigned char bulk_payload[BULK_BYTES_MOST];

static void open_wide(ctest_t *test, uint32_t group_extra) {
    kit_reset();
    wide_reset();
    config = kit_config(&wide_application);
    config.group_bytes += group_extra;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static evhost_rc push_tick(uint16_t system, uint64_t value) {
    wide_note note = {.value = value};
    evhost_input input = kit_input(system, system == VENUE ? HALL_TICK : DOOR_TICK, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_bulk(uint64_t value, uint16_t tail_bytes) {
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = tail_bytes, .reserved = 0};
    evhost_input input;
    memset(bulk_payload, 'b', sizeof bulk_payload);
    memcpy(bulk_payload, &bulk, sizeof bulk);
    input = kit_input(VENUE, HALL_BULK, bulk_payload, (uint32_t)sizeof bulk + tail_bytes);
    return evhost_push(&kit_host, &input);
}

static uint32_t bulk_step_bytes(uint32_t tail_bytes) {
    return EV_RECORD_EVENT_OVERHEAD + ((uint32_t)sizeof(wide_bulk) + tail_bytes + 7u) / 8u * 8u + NOTE_RECORD_BYTES;
}

static void expect_run(ctest_t *test, evhost_rc result, uint32_t steps) {
    evhost_ran ran;
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), result);
    CHECK_EQ_U64(test, ran.steps, steps);
}

static void t_a_step_reserves_the_bound_of_its_start_kind(ctest_t *test) {
    evhost_ran ran;
    uint64_t fsyncs;
    open_wide(test, 0);
    for (uint64_t value = 1; value <= KIT_GROUP_STEPS; value++) CHECK_EQ_I64(test, push_tick(VENUE, value), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, KIT_GROUP_STEPS);
    CHECK_EQ_U64(test, ran.records, 2u * KIT_GROUP_STEPS);
    CHECK_EQ_U64(test, ran.bytes, KIT_GROUP_STEPS * TICK_STEP_BYTES);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->ticks, KIT_GROUP_STEPS);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_the_ticks_of_one_second_share_a_group(ctest_t *test) {
    uint64_t fsyncs;
    open_wide(test, 0);
    for (uint64_t value = 1; value <= 5; value++) CHECK_EQ_I64(test, push_tick(VENUE, value), EVHOST_OK);
    CHECK_EQ_I64(test, push_tick(LOBBY, 6), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, 6);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->ticks, 5);
    CHECK_EQ_U64(test, wide_door_state()->ticks, 1);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->calls, 1);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 4);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_routed_step_reserves_its_routed_bound(ctest_t *test) {
    open_wide(test, 0);
    CHECK_EQ_I64(test, push_tick(LOBBY, 1), EVHOST_OK);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_I64(test, push_tick(VENUE, 2), EVHOST_OK);
    expect_run(test, EVHOST_OK, 2);
    CHECK_EQ_U64(test, wide_hall_state()->calls, 1);
    CHECK_EQ_U64(test, wide_hall_state()->ticks, 1);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_step_larger_than_the_room_left_cuts_the_group(ctest_t *test) {
    evhost_ran ran;
    open_wide(test, 0);
    CHECK_EQ_I64(test, push_tick(VENUE, 1), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(2, BULK_TAIL_MAX), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(3, BULK_TAIL_MAX), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 2);
    CHECK_EQ_U64(test, ran.bytes, TICK_STEP_BYTES + bulk_step_bytes(BULK_TAIL_MAX));
    CHECK(test, KIT_GROUP_BYTES - ran.bytes < BULK_RESERVATION);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_step_at_exactly_its_bound_fits(ctest_t *test) {
    evhost_ran ran;
    open_wide(test, 0);
    CHECK_EQ_I64(test, push_bulk(1, FIRST_TAIL_FITS), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(2, BULK_TAIL_MAX), EVHOST_OK);
    CHECK_EQ_U64(test, KIT_GROUP_BYTES - bulk_step_bytes(FIRST_TAIL_FITS), BULK_RESERVATION);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 2);
    CHECK_EQ_U64(test, ran.bytes, bulk_step_bytes(FIRST_TAIL_FITS) + bulk_step_bytes(BULK_TAIL_MAX));
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_one_byte_more_cuts_the_group(ctest_t *test) {
    open_wide(test, GROUP_ODD_BYTES);
    CHECK_EQ_I64(test, push_bulk(1, FIRST_TAIL_FITS + 8u), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(2, BULK_TAIL_MAX), EVHOST_OK);
    CHECK_EQ_U64(test, KIT_GROUP_BYTES + GROUP_ODD_BYTES - bulk_step_bytes(FIRST_TAIL_FITS + 8u), BULK_RESERVATION - 1u);
    expect_run(test, EVHOST_OK, 1);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_the_start_group_holds_every_rt_started(ctest_t *test) {
    uint32_t count;
    open_wide(test, 0);
    count = kit_walk();
    CHECK(test, count != UINT32_MAX && count >= 3u);
    CHECK_EQ_U64(test, kit_records[count - 1u].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, kit_records[count - 2u].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, kit_records[count - 1u].group, kit_records[count - 2u].group);
    CHECK_EQ_U64(test, wide_hall_state()->starts, 1);
    CHECK_EQ_U64(test, wide_door_state()->starts, 1);
}

CTEST_SUITE("evhost_reserve", {"a_step_reserves_the_bound_of_its_start_kind", t_a_step_reserves_the_bound_of_its_start_kind},
            {"the_ticks_of_one_second_share_a_group", t_the_ticks_of_one_second_share_a_group},
            {"a_routed_step_reserves_its_routed_bound", t_a_routed_step_reserves_its_routed_bound},
            {"a_step_larger_than_the_room_left_cuts_the_group", t_a_step_larger_than_the_room_left_cuts_the_group},
            {"a_step_at_exactly_its_bound_fits", t_a_step_at_exactly_its_bound_fits},
            {"one_byte_more_cuts_the_group", t_one_byte_more_cuts_the_group},
            {"the_start_group_holds_every_rt_started", t_the_start_group_holds_every_rt_started})
