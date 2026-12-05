#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

enum { REQUESTS_TOGETHER = 4, BIG_TAIL = 100, FILE_MOST = 65536, ALMOST_A_SECOND_MS = 999, RUN_EVERY_MS = 100, BACK_SECONDS = 5 };

static evhost_config config;
static const evhost_wait_kind bulk_waits[] = {{.system = VENUE, .kind = HALL_BULK}};
static const evhost_wait_kind many_waits[EVHOST_MAX_WAIT_KINDS + 1];
static unsigned char first_file[FILE_MOST];
static unsigned char second_file[FILE_MOST];

static evhost_rc open_wide(const evhost_wait_kind *waits, uint16_t count) {
    kit_reset();
    wide_reset();
    config = kit_config(&wide_application);
    config.wait_kinds = waits;
    config.wait_kind_count = count;
    if (count <= EVHOST_MAX_WAIT_KINDS && (waits != NULL || count == 0)) config.reserve_bytes = evhost_drain_bytes(&config);
    return kit_open(&config, NULL);
}

static evhost_rc push_tick(uint16_t system, uint64_t value) {
    wide_note note = {.value = value};
    evhost_input input = kit_input(system, system == VENUE ? HALL_TICK : DOOR_TICK, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_bulk(uint64_t value) {
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = 0, .reserved = 0};
    evhost_input input = kit_input(VENUE, HALL_BULK, &bulk, sizeof bulk);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_big_bulk(uint64_t value) {
    static unsigned char big_bulk[sizeof(wide_bulk) + BIG_TAIL];
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = BIG_TAIL, .reserved = 0};
    evhost_input input;
    memcpy(big_bulk, &bulk, sizeof bulk);
    memset(big_bulk + sizeof bulk, 'a', BIG_TAIL);
    input = kit_input(VENUE, HALL_BULK, big_bulk, sizeof big_bulk);
    return evhost_push(&kit_host, &input);
}

static void expect_run(ctest_t *test, evhost_rc result, uint32_t steps) {
    evhost_ran ran;
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), result);
    CHECK_EQ_U64(test, ran.steps, steps);
}

static uint64_t seq_of(uint16_t system, uint16_t kind) {
    uint32_t count = kit_walk();
    for (uint32_t index = 0; index < count && count != UINT32_MAX; index++) {
        const kit_record *record = &kit_records[index];
        if (record->system == system && record->kind == kind) return record->seq;
    }
    return 0;
}

static uint64_t group_of(uint16_t system, uint16_t kind) {
    uint32_t count = kit_walk();
    for (uint32_t index = 0; index < count && count != UINT32_MAX; index++) {
        const kit_record *record = &kit_records[index];
        if (record->system == system && record->kind == kind) return record->group;
    }
    return 0;
}

static void open_waiting(ctest_t *test) {
    CHECK_EQ_I64(test, open_wide(bulk_waits, 1), EVHOST_OK);
}

static void t_a_close_waits_for_the_next_group(ctest_t *test) {
    uint64_t size;
    uint64_t fsyncs;
    open_waiting(test);
    size = kit_file_size();
    fsyncs = simfs_fsyncs(&kit_fs);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    CHECK_EQ_U64(test, kit_file_size(), size);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs), fsyncs);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 0);
    CHECK_EQ_I64(test, push_tick(LOBBY, 2), EVHOST_OK);
    expect_run(test, EVHOST_OK, 2);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
    CHECK_EQ_U64(test, wide_door_state()->ticks, 1);
    CHECK_EQ_U64(test, group_of(VENUE, HALL_BULK), group_of(LOBBY, DOOR_TICK));
}

static void t_a_waiting_close_goes_in_the_next_group(ctest_t *test) {
    uint64_t fsyncs;
    open_waiting(test);
    CHECK_EQ_I64(test, push_tick(LOBBY, 1), EVHOST_OK);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_I64(test, push_bulk(2), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, 2);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->calls, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
    CHECK_EQ_U64(test, group_of(VENUE, HALL_BULK), group_of(VENUE, HALL_CALL));
    CHECK(test, seq_of(VENUE, HALL_CALL) < seq_of(VENUE, HALL_BULK));
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_lone_close_is_written_after_a_second_by_the_stamp_source(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    simclock_advance(&kit_clock, ALMOST_A_SECOND_MS);
    expect_run(test, EVHOST_IDLE, 0);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 0);
    simclock_advance(&kit_clock, 1);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
}

static void t_a_waiting_close_is_written_within_a_second(ctest_t *test) {
    uint64_t waited = 0;
    evhost_rc result = EVHOST_IDLE;
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    while (result == EVHOST_IDLE && waited <= EVHOST_WAIT_MS) {
        result = evhost_run(&kit_host, NULL);
        if (result == EVHOST_IDLE) simclock_advance(&kit_clock, RUN_EVERY_MS);
        if (result == EVHOST_IDLE) waited += RUN_EVERY_MS;
    }
    CHECK_EQ_I64(test, result, EVHOST_OK);
    CHECK_EQ_U64(test, waited, EVHOST_WAIT_MS);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
}

static void t_a_source_going_back_makes_the_close_ready(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS - BACK_SECONDS, KIT_WALL_MS);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
}

static void t_an_unknown_source_makes_the_close_ready(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    simclock_init(&kit_clock, 1);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_I64(test, push_bulk(2), EVHOST_OK);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, KIT_WALL_MS);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
}

static void t_an_input_behind_a_waiting_close_keeps_order(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    CHECK_EQ_I64(test, push_tick(VENUE, 2), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(3), EVHOST_OK);
    expect_run(test, EVHOST_OK, 3);
    CHECK_EQ_U64(test, seq_of(VENUE, HALL_BULK) + 2u, seq_of(VENUE, HALL_TICK));
    CHECK_EQ_U64(test, group_of(VENUE, HALL_BULK), group_of(VENUE, HALL_TICK));
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_lone_close_with_no_further_input_is_written_by_the_next_tick(ctest_t *test) {
    uint64_t fsyncs;
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    simclock_advance(&kit_clock, RUN_EVERY_MS);
    CHECK_EQ_I64(test, push_tick(VENUE, 2), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, 2);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
    CHECK_EQ_U64(test, wide_hall_state()->ticks, 1);
}

static void t_a_waiting_close_is_written_when_the_host_closes(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    evhost_close(&kit_host);
    CHECK(test, !kit_lock_held());
    wide_reset();
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
    CHECK(test, !kit_host.waits[VENUE].held);
}

static void t_a_second_waiting_close_makes_both_ready(ctest_t *test) {
    uint64_t fsyncs;
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
    CHECK_EQ_I64(test, push_bulk(2), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(3), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, 3);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 3);
    CHECK_EQ_I64(test, push_bulk(4), EVHOST_OK);
    expect_run(test, EVHOST_IDLE, 0);
}

static void t_a_waiting_close_never_refuses_a_ready_request(ctest_t *test) {
    uint64_t fsyncs;
    open_waiting(test);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    CHECK(test, kit_host.waits[VENUE].held);
    for (uint64_t value = 2; value <= REQUESTS_TOGETHER + 1u; value++) CHECK_EQ_I64(test, push_tick(VENUE, value), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, REQUESTS_TOGETHER + 1u);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK_EQ_U64(test, group_of(VENUE, HALL_BULK), group_of(VENUE, HALL_TICK));
    CHECK(test, seq_of(VENUE, HALL_BULK) < seq_of(VENUE, HALL_TICK));
    CHECK_EQ_I64(test, push_bulk(9), EVHOST_OK);
    for (uint64_t value = 10; value < 10u + HALL_INBOX_INPUTS; value++) CHECK_EQ_I64(test, push_tick(VENUE, value), EVHOST_OK);
    CHECK_EQ_I64(test, push_tick(VENUE, 99), EVHOST_FULL);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
    CHECK_EQ_U64(test, wide_hall_state()->ticks, REQUESTS_TOGETHER + HALL_INBOX_INPUTS);
}

static void t_a_marked_input_too_large_to_hold_is_ready_at_once(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_big_bulk(1), EVHOST_OK);
    CHECK(test, !kit_host.waits[VENUE].held);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 1);
}

static void t_a_marked_input_behind_a_ready_one_keeps_its_place(ctest_t *test) {
    open_waiting(test);
    CHECK_EQ_I64(test, push_tick(VENUE, 1), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(2), EVHOST_OK);
    CHECK(test, !kit_host.waits[VENUE].held);
    expect_run(test, EVHOST_OK, 2);
    CHECK(test, seq_of(VENUE, HALL_TICK) < seq_of(VENUE, HALL_BULK));
}

static void t_the_reserve_counts_the_held_entry(ctest_t *test) {
    static evhost_config plain;
    static evhost_config marked;
    plain = kit_config(&wide_application);
    marked = plain;
    marked.wait_kinds = bulk_waits;
    marked.wait_kind_count = 1;
    CHECK_EQ_U64(test, evhost_drain_bytes(&marked), evhost_drain_bytes(&plain) + WIDE_STEP_BYTES);
    marked.reserve_bytes = evhost_drain_bytes(&plain);
    CHECK_EQ_U64(test, evhost_memory_bytes(&marked), 0);
    marked.reserve_bytes = evhost_drain_bytes(&plain) + WIDE_STEP_BYTES;
    CHECK(test, evhost_memory_bytes(&marked) > 0);
}

static bool ticks_scenario(const evhost_wait_kind *waits, uint16_t count, unsigned char *into, uint64_t *size) {
    bool going = open_wide(waits, count) == EVHOST_OK;
    for (uint64_t value = 1; value <= 3 && going; value++) {
        going = push_tick(VENUE, value) == EVHOST_OK && push_tick(LOBBY, value + 10u) == EVHOST_OK;
        going = going && evhost_run(&kit_host, NULL) == EVHOST_OK && kit_drain(NULL) == EVHOST_IDLE;
    }
    going = going && push_tick(LOBBY, 20) == EVHOST_OK && evhost_run(&kit_host, NULL) == EVHOST_OK;
    evhost_close(&kit_host);
    return going && kit_read_file(into, FILE_MOST, size);
}

static void t_an_empty_mark_list_groups_as_before(ctest_t *test) {
    uint64_t first = 0;
    uint64_t second = 0;
    uint64_t fsyncs;
    CHECK(test, ticks_scenario(NULL, 0, first_file, &first));
    CHECK(test, ticks_scenario(bulk_waits, 1, second_file, &second));
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
    CHECK_EQ_I64(test, open_wide(NULL, 0), EVHOST_OK);
    CHECK_EQ_I64(test, push_bulk(1), EVHOST_OK);
    fsyncs = simfs_fsyncs(&kit_fs);
    expect_run(test, EVHOST_OK, 1);
    CHECK_EQ_U64(test, simfs_fsyncs(&kit_fs) - fsyncs, 2);
    CHECK(test, !kit_host.waits[VENUE].held);
}

static void t_a_mark_list_the_host_cannot_keep_is_refused(ctest_t *test) {
    static const evhost_wait_kind outside[] = {{.system = 2, .kind = HALL_BULK}};
    static const evhost_wait_kind emitted[] = {{.system = VENUE, .kind = HALL_NOTE}};
    static const evhost_wait_kind started[] = {{.system = VENUE, .kind = EV_KIND_STARTED}};
    CHECK_EQ_I64(test, open_wide(many_waits, EVHOST_MAX_WAIT_KINDS + 1), EVHOST_ARG);
    CHECK_EQ_I64(test, open_wide(NULL, 1), EVHOST_ARG);
    CHECK_EQ_I64(test, open_wide(outside, 1), EVHOST_ARG);
    CHECK(test, !kit_lock_held());
    CHECK_EQ_I64(test, open_wide(emitted, 1), EVHOST_ARG);
    CHECK(test, !kit_lock_held());
    CHECK_EQ_I64(test, open_wide(started, 1), EVHOST_ARG);
    CHECK(test, !kit_lock_held());
    CHECK_EQ_I64(test, open_wide(many_waits, EVHOST_MAX_WAIT_KINDS), EVHOST_ARG);
    CHECK_EQ_I64(test, open_wide(bulk_waits, 1), EVHOST_OK);
}

CTEST_SUITE("evhost_wait", {"a_close_waits_for_the_next_group", t_a_close_waits_for_the_next_group},
            {"a_waiting_close_goes_in_the_next_group", t_a_waiting_close_goes_in_the_next_group},
            {"a_lone_close_is_written_after_a_second_by_the_stamp_source",
             t_a_lone_close_is_written_after_a_second_by_the_stamp_source},
            {"a_waiting_close_is_written_within_a_second", t_a_waiting_close_is_written_within_a_second},
            {"a_source_going_back_makes_the_close_ready", t_a_source_going_back_makes_the_close_ready},
            {"an_unknown_source_makes_the_close_ready", t_an_unknown_source_makes_the_close_ready},
            {"an_input_behind_a_waiting_close_keeps_order", t_an_input_behind_a_waiting_close_keeps_order},
            {"a_lone_close_with_no_further_input_is_written_by_the_next_tick",
             t_a_lone_close_with_no_further_input_is_written_by_the_next_tick},
            {"a_waiting_close_is_written_when_the_host_closes", t_a_waiting_close_is_written_when_the_host_closes},
            {"a_second_waiting_close_makes_both_ready", t_a_second_waiting_close_makes_both_ready},
            {"a_waiting_close_never_refuses_a_ready_request", t_a_waiting_close_never_refuses_a_ready_request},
            {"a_marked_input_too_large_to_hold_is_ready_at_once", t_a_marked_input_too_large_to_hold_is_ready_at_once},
            {"a_marked_input_behind_a_ready_one_keeps_its_place", t_a_marked_input_behind_a_ready_one_keeps_its_place},
            {"the_reserve_counts_the_held_entry", t_the_reserve_counts_the_held_entry},
            {"an_empty_mark_list_groups_as_before", t_an_empty_mark_list_groups_as_before},
            {"a_mark_list_the_host_cannot_keep_is_refused", t_a_mark_list_the_host_cannot_keep_is_refused})
