#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

enum { CRASH_TAIL = 500 };

typedef struct wide_tally {
    hall_count hall;
    door_count door;
    uint32_t received;
} wide_tally;

static evhost_config config;
static _Alignas(8) unsigned char bulk_payload[sizeof(wide_bulk) + CRASH_TAIL];

static void push_tick(uint16_t system, uint64_t value) {
    wide_note note = {.value = value};
    evhost_input input = kit_input(system, system == VENUE ? HALL_TICK : DOOR_TICK, &note, sizeof note);
    (void)evhost_push(&kit_host, &input);
}

static void push_bulk(uint64_t value) {
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = CRASH_TAIL, .reserved = 0};
    evhost_input input = kit_input(VENUE, HALL_BULK, bulk_payload, sizeof bulk_payload);
    memset(bulk_payload, 'c', sizeof bulk_payload);
    memcpy(bulk_payload, &bulk, sizeof bulk);
    (void)evhost_push(&kit_host, &input);
}

static void first_process(void) {
    config = kit_config(&wide_application);
    (void)kit_open(&config, NULL);
    for (uint64_t value = 1; value <= 5; value++) push_tick(VENUE, value);
    push_tick(LOBBY, 6);
    (void)evhost_run(&kit_host, NULL);
    push_bulk(7);
    push_tick(LOBBY, 8);
    push_tick(VENUE, 9);
    (void)kit_drain(NULL);
    push_tick(LOBBY, 10);
    push_bulk(11);
    (void)kit_drain(NULL);
    evhost_close(&kit_host);
}

static uint64_t scenario_steps(void) {
    kit_reset();
    wide_reset();
    first_process();
    return simfs_steps(&kit_fs);
}

static void count_record(const kit_record *record, wide_tally *tally) {
    hall_count *hall = &tally->hall;
    door_count *door = &tally->door;
    if (record->type == RAWFILE_RECEIVED) tally->received++;
    if (record->system == VENUE) {
        hall->ticks += record->kind == HALL_TICK;
        hall->bulks += record->kind == HALL_BULK;
        hall->calls += record->kind == HALL_CALL;
        hall->notes += record->kind == HALL_NOTE;
        hall->starts += record->kind == EV_KIND_STARTED;
    }
    if (record->system == LOBBY) {
        door->ticks += record->kind == DOOR_TICK;
        door->calls += record->kind == DOOR_CALL;
        door->starts += record->kind == EV_KIND_STARTED;
    }
}

static bool step_whole(uint32_t count, uint32_t index) {
    const kit_record *record = &kit_records[index];
    if (record->type != RAWFILE_EVENT || record->cause == 0) return true;
    for (uint32_t other = 0; other < count; other++) {
        const kit_record *cause = &kit_records[other];
        bool stepped = cause->type == RAWFILE_EVENT || cause->type == RAWFILE_RECEIVED;
        if (stepped && cause->system == record->system && cause->seq == record->cause) return cause->group == record->group;
    }
    return false;
}

static bool stepped(const kit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static bool joins_another_system(uint32_t index) {
    const kit_record *record = &kit_records[index];
    for (uint32_t earlier = index; earlier > 0; earlier--) {
        const kit_record *before = &kit_records[earlier - 1u];
        if (before->group != record->group) return false;
        if (stepped(before) && before->system != record->system) return true;
    }
    return false;
}

static bool file_sound(wide_tally *tally, bool *shared) {
    uint32_t count = kit_walk();
    memset(tally, 0, sizeof *tally);
    if (count == UINT32_MAX) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!step_whole(count, index)) return false;
        count_record(&kit_records[index], tally);
        if (stepped(&kit_records[index]) && joins_another_system(index)) *shared = true;
    }
    return true;
}

static void expect_sound(ctest_t *test, bool *shared, bool drained) {
    wide_tally tally;
    CHECK(test, file_sound(&tally, shared));
    CHECK_EQ_MEM(test, &tally.hall, sizeof tally.hall, wide_hall_state(), sizeof(hall_count));
    CHECK_EQ_MEM(test, &tally.door, sizeof tally.door, wide_door_state(), sizeof(door_count));
    CHECK_EQ_U64(test, tally.received, tally.hall.calls);
    CHECK(test, tally.hall.calls <= tally.door.calls);
    if (drained) CHECK_EQ_U64(test, tally.hall.calls, tally.door.calls);
}

static void second_process(ctest_t *test, bool *shared) {
    wide_reset();
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    expect_sound(test, shared, false);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    expect_sound(test, shared, true);
    evhost_close(&kit_host);
}

static void t_a_fuller_group_cut_at_each_write_reopens_whole(ctest_t *test) {
    uint64_t steps = scenario_steps();
    bool shared = false;
    CHECK(test, steps > 20);
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        wide_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
        first_process();
        CHECK(test, simfs_revive(&kit_fs));
        kit_process_died();
        second_process(test, &shared);
    }
    CHECK(test, shared);
}

static void t_a_fuller_group_crashed_in_the_same_process_reopens_whole(ctest_t *test) {
    uint64_t steps = scenario_steps();
    bool shared = false;
    for (uint64_t step = 1; step <= steps; step++) {
        kit_reset();
        wide_reset();
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_CRASH, step}));
        first_process();
        kit_process_died();
        second_process(test, &shared);
    }
    CHECK(test, shared);
}

static void t_without_a_fault_groups_hold_steps_of_both_systems(ctest_t *test) {
    bool shared = false;
    kit_reset();
    wide_reset();
    first_process();
    kit_process_died();
    second_process(test, &shared);
    CHECK(test, shared);
}

CTEST_SUITE("evhost_crash_wide",
            {"a_fuller_group_cut_at_each_write_reopens_whole", t_a_fuller_group_cut_at_each_write_reopens_whole},
            {"a_fuller_group_crashed_in_the_same_process_reopens_whole",
             t_a_fuller_group_crashed_in_the_same_process_reopens_whole},
            {"without_a_fault_groups_hold_steps_of_both_systems", t_without_a_fault_groups_hold_steps_of_both_systems})
