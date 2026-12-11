#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"
#include "lib/rt/evhost/wide_before_raw.h"
#include "lib/rt/evreplay/evreplay.h"

enum {
    REPLAY_MEMORY = 1024 * 1024,
    REPLAY_SCRATCH = 64,
    REPLAY_KINDS = 64,
    REPLAY_REFS = 64,
    REPLAY_INSTANCES = 8,
    SCENARIO_TAIL = 300,
    SCENARIO_STEPS = 14,
    BEFORE_GROUPS = 14
};

static evhost_config config;
static _Alignas(8) unsigned char bulk_payload[sizeof(wide_bulk) + SCENARIO_TAIL];

static evhost_rc push_tick(uint16_t system, uint64_t value) {
    wide_note note = {.value = value};
    evhost_input input = kit_input(system, system == VENUE ? HALL_TICK : DOOR_TICK, &note, sizeof note);
    return evhost_push(&kit_host, &input);
}

static evhost_rc push_bulk(uint64_t value) {
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = SCENARIO_TAIL, .reserved = 0};
    evhost_input input = kit_input(VENUE, HALL_BULK, bulk_payload, sizeof bulk_payload);
    memset(bulk_payload, 'r', sizeof bulk_payload);
    memcpy(bulk_payload, &bulk, sizeof bulk);
    return evhost_push(&kit_host, &input);
}

static bool first_second(void) {
    bool pushed = true;
    for (uint64_t value = 1; value <= 5; value++) pushed = pushed && push_tick(VENUE, value) == EVHOST_OK;
    return pushed && push_tick(LOBBY, 6) == EVHOST_OK;
}

static bool scenario(void) {
    bool pushed = true;
    if (kit_open(&config, NULL) != EVHOST_OK) return false;
    pushed = first_second() && kit_drain(NULL) == EVHOST_IDLE;
    pushed = pushed && push_bulk(7) == EVHOST_OK && push_tick(VENUE, 8) == EVHOST_OK;
    pushed = pushed && push_tick(LOBBY, 9) == EVHOST_OK && push_bulk(10) == EVHOST_OK;
    pushed = pushed && kit_drain(NULL) == EVHOST_IDLE;
    evhost_close(&kit_host);
    return pushed;
}

static core_str_t event_name(void) {
    static const char name[] = "events";
    return (core_str_t){.ptr = name, .len = sizeof name - 1u};
}

static evreplay_rc replay_now(evreplay_report *replayed) {
    static evreplay replay;
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[REPLAY_MEMORY];
    static _Alignas(8) unsigned char scratch[REPLAY_SCRATCH];
    static evplan_kind kinds[REPLAY_KINDS];
    static evplan_ref refs[REPLAY_REFS];
    static evplan_instance instances[REPLAY_INSTANCES];
    evreplay_config replay_config = {.application = &wide_application, .file_name = event_name(), .guard = &guard,
                                     .tables = {kinds, REPLAY_KINDS, refs, REPLAY_REFS, instances, REPLAY_INSTANCES},
                                     .memory = memory, .memory_bytes = sizeof memory, .scratch = scratch,
                                     .scratch_bytes = sizeof scratch, .group_bytes = KIT_GROUP_BYTES,
                                     .window_bytes = KIT_WINDOW_BYTES};
    replay_config.files = simfs_port(&kit_fs);
    guard.poisoned = false;
    return evreplay_run(&replay, &replay_config, replayed);
}

static uint32_t step_groups(void) {
    uint32_t count = kit_walk();
    uint32_t groups = 0;
    uint64_t last = UINT64_MAX;
    for (uint32_t index = 0; index < count && count != UINT32_MAX; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        if (stepped && record->group != last) groups++;
        if (stepped) last = record->group;
    }
    return groups;
}

static void start(void) {
    kit_reset();
    wide_reset();
    config = kit_config(&wide_application);
}

static void t_a_file_written_after_replays_same(ctest_t *test) {
    evreplay_report replayed;
    start();
    CHECK(test, scenario());
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.steps, SCENARIO_STEPS);
    CHECK(test, step_groups() < BEFORE_GROUPS);
}

static void t_a_file_with_waiting_inputs_replays_same(ctest_t *test) {
    static const evhost_wait_kind waits[] = {{.system = VENUE, .kind = HALL_BULK}};
    evreplay_report replayed;
    start();
    config.wait_kinds = waits;
    config.wait_kind_count = 1;
    config.reserve_bytes = evhost_drain_bytes(&config);
    CHECK(test, scenario());
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.steps, SCENARIO_STEPS);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 2);
}

static void t_a_file_written_before_replays_same(ctest_t *test) {
    evreplay_report replayed;
    start();
    CHECK(test, kit_write_file(wide_before_raw, wide_before_raw_len));
    CHECK_EQ_U64(test, step_groups(), BEFORE_GROUPS);
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.steps, SCENARIO_STEPS);
}

static void t_a_file_written_before_and_continued_replays_same(ctest_t *test) {
    evreplay_report replayed;
    uint32_t before;
    start();
    CHECK(test, kit_write_file(wide_before_raw, wide_before_raw_len));
    before = step_groups();
    CHECK(test, scenario());
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.steps, 2u * SCENARIO_STEPS);
    CHECK(test, step_groups() - before < BEFORE_GROUPS);
    CHECK_EQ_U64(test, wide_hall_state()->bulks, 4);
}

static void t_a_file_with_links_in_group_replays_same(ctest_t *test) {
    evreplay_report replayed;
    uint32_t apart;
    start();
    CHECK(test, scenario());
    apart = step_groups();
    start();
    config.links_in_group = true;
    CHECK(test, scenario());
    CHECK_EQ_I64(test, replay_now(&replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.steps, SCENARIO_STEPS);
    CHECK(test, step_groups() < apart);
}

CTEST_SUITE("evhost_replay", {"a_file_written_after_replays_same", t_a_file_written_after_replays_same},
            {"a_file_with_waiting_inputs_replays_same", t_a_file_with_waiting_inputs_replays_same},
            {"a_file_with_links_in_group_replays_same", t_a_file_with_links_in_group_replays_same},
            {"a_file_written_before_replays_same", t_a_file_written_before_replays_same},
            {"a_file_written_before_and_continued_replays_same", t_a_file_written_before_and_continued_replays_same})
