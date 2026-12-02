#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evreplay/evreplay.h"

enum {
    IMAGE_BYTES = 512 * 1024,
    HEAD_BYTES = 48,
    PAIR_FLOOR = 104704,
    PAIR_CUT = 48 + KIT_GROUP_BYTES + 40 + 2 * KIT_BLOCK_BYTES,
    COMMIT_APPEND_STEP = 3,
    WIDE_LEN = 65472,
    REPLAY_MEMORY = 1024 * 1024,
    REPLAY_SCRATCH = 64,
    GARBAGE_BYTES = 777
};

typedef struct {
    uint64_t synced;
    uint64_t size;
} kit_tear_seen;

static evhost_config config;
static evhost_report report;
static unsigned char g_before[IMAGE_BYTES];
static unsigned char g_now[IMAGE_BYTES];
static unsigned char g_side[IMAGE_BYTES];
static uint64_t g_before_size;
static _Alignas(8) unsigned char g_wide[KIT_GROUP_BYTES + 64];

static core_str_t event_name(void) {
    return core_str_from_cstr("events");
}

static core_str_t side_name(void) {
    return core_str_from_cstr("events.cut");
}

static ports_kfs_t files(void) {
    return simfs_port(&kit_fs);
}

static uint32_t crc32c(const unsigned char *bytes, uint64_t count) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint64_t index = 0; index < count; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0; bit < 8u; bit++) crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static uint64_t load_le(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t index = count; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

static uint64_t size_of(core_str_t name) {
    size_t size = 0;
    ports_kfs_err_t err = files().ops->read_all(files().ctx, name, NULL, 0, &size);
    return err == PORTS_KFS_OK || err == PORTS_KFS_E_TOO_BIG ? size : UINT64_MAX;
}

static bool read_into(core_str_t name, unsigned char *into, uint64_t *size) {
    size_t got = 0;
    bool done = files().ops->read_all(files().ctx, name, into, IMAGE_BYTES, &got) == PORTS_KFS_OK;
    *size = got;
    return done;
}

static bool snapshot(void) {
    return read_into(event_name(), g_before, &g_before_size);
}

static bool event_unchanged(void) {
    uint64_t size = 0;
    return read_into(event_name(), g_now, &size) && size == g_before_size && memcmp(g_now, g_before, size) == 0;
}

static bool prefix_kept(uint64_t synced) {
    uint64_t size = 0;
    return read_into(event_name(), g_now, &size) && size > synced && memcmp(g_now, g_before, synced) == 0;
}

static bool head_crc_holds(const unsigned char *head, uint64_t length) {
    unsigned char pair[8];
    uint32_t head_crc = crc32c(head + 12, HEAD_BYTES - 12);
    uint32_t bytes_crc = crc32c(head + HEAD_BYTES, length);
    for (uint32_t index = 0; index < 4u; index++) {
        pair[index] = (unsigned char)((head_crc >> (8u * index)) & 0xFFu);
        pair[4u + index] = (unsigned char)((bytes_crc >> (8u * index)) & 0xFFu);
    }
    return load_le(head + 8, 4) == crc32c(pair, sizeof pair);
}

static bool side_record_holds(uint64_t at, uint64_t offset, uint64_t length) {
    uint64_t size = 0;
    const unsigned char *head = g_side + at;
    if (!read_into(side_name(), g_side, &size) || at > size || size - at < HEAD_BYTES + length) return false;
    if (memcmp(head, "rawcut01", 8) != 0 || load_le(head + 12, 4) != 0 || !head_crc_holds(head, length)) return false;
    if (load_le(head + 16, 8) != offset || load_le(head + 24, 8) != length) return false;
    if (load_le(head + 32, 8) != offset + length || load_le(head + 44, 4) != KIT_GROUP_BYTES) return false;
    if (load_le(head + 40, 4) != crc32c(g_before, 64)) return false;
    return offset + length <= g_before_size && memcmp(head + HEAD_BYTES, g_before + offset, length) == 0;
}

static bool limit_free(uint64_t free_bytes) {
    uint64_t side = size_of(side_name());
    uint64_t used = size_of(event_name()) + (side == UINT64_MAX ? 0 : side);
    return simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, used + free_bytes});
}

static bool crash_at_commit_append(kit_tear_seen *seen) {
    if (kit_open(&config, &report) != EVHOST_OK || kit_ask(1, ACT_REPLY) != EVHOST_OK) return false;
    seen->synced = evhost_synced_end(&kit_host);
    if (!simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_DIE, COMMIT_APPEND_STEP})) return false;
    if (evhost_run(&kit_host, NULL) != EVHOST_IO || !simfs_revive(&kit_fs)) return false;
    kit_process_died();
    seen->size = size_of(event_name());
    return seen->size > seen->synced && snapshot();
}

static bool start_written_after(uint64_t offset) {
    uint32_t count = kit_walk();
    uint32_t opens = 0;
    uint32_t starts = 0;
    for (uint32_t index = 0; index < count && count != UINT32_MAX; index++) {
        if (kit_records[index].offset < offset) continue;
        opens += kit_records[index].type == RAWFILE_OPEN;
        starts += kit_records[index].type == RAWFILE_EVENT && kit_records[index].kind == EV_KIND_STARTED;
    }
    return opens == 1 && starts == 2;
}

static void check_saved(ctest_t *test, const kit_tear_seen *seen, uint64_t saved_at) {
    CHECK_EQ_I64(test, report.result, EVHOST_OK);
    CHECK_EQ_U64(test, report.file, RAWFILE_OK);
    CHECK(test, report.saved);
    CHECK_EQ_U64(test, report.saved_at, saved_at);
    CHECK_EQ_U64(test, report.torn_bytes, seen->size - seen->synced);
    CHECK(test, side_record_holds(saved_at, seen->synced, seen->size - seen->synced));
    CHECK(test, prefix_kept(seen->synced));
    CHECK(test, start_written_after(seen->synced));
    CHECK(test, kit_states_match());
}

static void t_open_reports_the_saved_cut(ctest_t *test) {
    kit_tear_seen seen;
    uint64_t side;
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, 0);
    evhost_close(&kit_host);
    side = size_of(side_name());
    CHECK_EQ_U64(test, side, HEAD_BYTES + seen.size - seen.synced);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, side);
    CHECK(test, side_record_holds(side, seen.synced, seen.size - seen.synced));
}

static void check_unsaved(ctest_t *test, const kit_tear_seen *seen) {
    CHECK_EQ_I64(test, report.result, EVHOST_UNSAVED);
    CHECK_EQ_U64(test, report.file, RAWFILE_UNSAVED);
    CHECK(test, !report.saved);
    CHECK_EQ_U64(test, report.torn_bytes, seen->size - seen->synced);
    CHECK(test, !evhost_is_open(&kit_host));
    CHECK(test, !kit_lock_held());
    CHECK(test, !kit_guard.poisoned);
    CHECK_EQ_U64(test, size_of(core_str_from_cstr("events.poisoned")), UINT64_MAX);
    CHECK(test, event_unchanged());
    CHECK_EQ_U64(test, kit_outlet.count, 0);
}

static void t_open_fails_unsaved_and_releases_the_lock(ctest_t *test) {
    kit_tear_seen seen;
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, crash_at_commit_append(&seen));
    kit_clear_outlet();
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_UNSAVED);
    check_unsaved(test, &seen);
    CHECK_EQ_U64(test, size_of(side_name()), UINT64_MAX);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, 0);
}

static void t_a_disk_filled_by_others_gives_unsaved(ctest_t *test) {
    kit_tear_seen seen;
    uint64_t side_size = 0;
    uint64_t side_after = 0;
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK(test, read_into(side_name(), g_wide, &side_size) && side_size > 0 && limit_free(0));
    kit_clear_outlet();
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_UNSAVED);
    check_unsaved(test, &seen);
    CHECK(test, read_into(side_name(), g_now, &side_after) && side_after == side_size);
    CHECK(test, memcmp(g_now, g_wide, side_size) == 0);
    CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, side_size);
}

static bool append_wide_group(kit_tear_seen *seen) {
    rawfile_event event = {.system = (uint16_t)(FRONT + 1), .origin = NULL,
                           .head = {.len = WIDE_LEN, .kind = DESK_ASK, .seq = 900}};
    uint32_t first = rawfile_put_event(g_wide, sizeof g_wide, &event);
    uint32_t second;
    event.head.len = 0;
    second = rawfile_put_event(g_wide + first, sizeof g_wide - first, &event);
    if (first == 0 || second == 0 || first + second != KIT_GROUP_BYTES) return false;
    if (!rawfile_seal(g_wide, first) || !rawfile_seal(g_wide + first, second)) return false;
    seen->synced = size_of(event_name());
    if (files().ops->append_sync(files().ctx, event_name(), g_wide, KIT_GROUP_BYTES) != PORTS_KFS_OK) return false;
    seen->size = size_of(event_name());
    return snapshot();
}

static void floor_after_a_host_crash(ctest_t *test) {
    kit_tear_seen seen;
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK(test, limit_free(PAIR_FLOOR));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, 0);
    CHECK_EQ_U64(test, kit_host.floor_bytes, PAIR_FLOOR);
}

static void t_the_floor_leaves_room_for_one_saved_cut(ctest_t *test) {
    kit_tear_seen seen;
    CHECK_EQ_U64(test, PAIR_CUT, 66680);
    floor_after_a_host_crash(test);
    kit_reset();
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK(test, append_wide_group(&seen));
    CHECK_EQ_U64(test, seen.size - seen.synced, KIT_GROUP_BYTES);
    CHECK(test, limit_free(PAIR_FLOOR - PAIR_CUT));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_UNSAVED);
    CHECK(test, event_unchanged());
    CHECK_EQ_U64(test, size_of(side_name()), HEAD_BYTES);
    CHECK(test, limit_free(PAIR_FLOOR));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    check_saved(test, &seen, HEAD_BYTES);
    CHECK_EQ_U64(test, report.torn_bytes, KIT_GROUP_BYTES);
}

static ports_kfs_ops_t g_counting_ops;
static uint32_t g_side_reads;

static bool names_side(core_str_t name) {
    return name.len == side_name().len && memcmp(name.ptr, side_name().ptr, name.len) == 0;
}

static ports_kfs_err_t counting_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *bytes) {
    g_side_reads += names_side(name);
    return simfs_port(&kit_fs).ops->read_all(ctx, name, buf, cap, bytes);
}

static ports_kfs_err_t counting_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *bytes) {
    g_side_reads += names_side(name);
    return simfs_port(&kit_fs).ops->read_at(ctx, name, offset, buf, cap, bytes);
}

static evreplay_rc replay_now(evreplay_report *replayed) {
    static evreplay replay;
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[REPLAY_MEMORY];
    static _Alignas(8) unsigned char scratch[REPLAY_SCRATCH];
    static evplan_kind kinds[64];
    static evplan_ref refs[64];
    static evplan_instance instances[8];
    evreplay_config replay_config = {.application = &pair_application, .file_name = event_name(), .guard = &guard,
                                     .tables = {kinds, 64, refs, 64, instances, 8}, .memory = memory,
                                     .memory_bytes = sizeof memory, .scratch = scratch, .scratch_bytes = sizeof scratch,
                                     .group_bytes = KIT_GROUP_BYTES, .window_bytes = KIT_WINDOW_BYTES};
    g_counting_ops = *simfs_port(&kit_fs).ops;
    g_counting_ops.read_all = counting_read_all;
    g_counting_ops.read_at = counting_read_at;
    replay_config.files = (ports_kfs_t){.ops = &g_counting_ops, .ctx = &kit_fs};
    return evreplay_run(&replay, &replay_config, replayed);
}

static bool same_replay(const evreplay_report *left, const evreplay_report *right) {
    if (left->result != right->result || left->torn_bytes != right->torn_bytes || left->records != right->records) return false;
    if (left->steps != right->steps || left->pending != right->pending || left->offset != right->offset) return false;
    return left->imported == right->imported && left->unrouted == right->unrouted && left->step_seq == right->step_seq;
}

static evreplay_rc replay_writes_nothing(evreplay_report *replayed, bool *quiet) {
    uint64_t steps = simfs_steps(&kit_fs);
    evreplay_rc result = replay_now(replayed);
    *quiet = *quiet && simfs_steps(&kit_fs) == steps && event_unchanged();
    return result;
}

static void t_replay_never_reads_the_side_file(ctest_t *test) {
    static evreplay_report present;
    static evreplay_report garbage;
    static evreplay_report absent;
    kit_tear_seen seen;
    bool quiet = true;
    kit_reset();
    config = kit_config(&pair_application);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK(test, crash_at_commit_append(&seen));
    CHECK(test, size_of(side_name()) != UINT64_MAX);
    CHECK_EQ_I64(test, replay_writes_nothing(&present, &quiet), EVREPLAY_SAME);
    memset(g_side, 0x5A, GARBAGE_BYTES);
    CHECK(test, files().ops->replace(files().ctx, side_name(), g_side, GARBAGE_BYTES, 0600) == PORTS_KFS_OK);
    CHECK_EQ_I64(test, replay_writes_nothing(&garbage, &quiet), EVREPLAY_SAME);
    CHECK(test, files().ops->remove(files().ctx, side_name()) == PORTS_KFS_OK);
    CHECK_EQ_I64(test, replay_writes_nothing(&absent, &quiet), EVREPLAY_SAME);
    CHECK(test, quiet);
    CHECK(test, same_replay(&present, &garbage) && same_replay(&present, &absent));
    CHECK_EQ_U64(test, present.torn_bytes, seen.size - seen.synced);
    CHECK_EQ_U64(test, g_side_reads, 0);
}

CTEST_SUITE("evhost_cut", {"open_reports_the_saved_cut", t_open_reports_the_saved_cut},
            {"open_fails_unsaved_and_releases_the_lock", t_open_fails_unsaved_and_releases_the_lock},
            {"a_disk_filled_by_others_gives_unsaved", t_a_disk_filled_by_others_gives_unsaved},
            {"the_floor_leaves_room_for_one_saved_cut", t_the_floor_leaves_room_for_one_saved_cut},
            {"replay_never_reads_the_side_file", t_replay_never_reads_the_side_file})
