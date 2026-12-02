#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    OLD_END = 64 + 2 * (FIXTURE_EVENT_BYTES + 40),
    TORN = FIXTURE_EVENT_BYTES + 20,
    VECTOR_TAIL = 24,
    BIG_LEN = 8000,
    TAIL_CAP = 48 * 1024,
    LONG_GROUPS = 20,
    LONG_PER_GROUP = 23
};

static const uint32_t vector_header_crc = 0xCC411AF9u;
static rawfile g_file;
static fixture_visits g_visits;
static side_walk g_walk;
static _Alignas(8) unsigned char g_tail[TAIL_CAP];

static const unsigned char vector_head[SIDE_HEAD_BYTES] = {
    0x72, 0x61, 0x77, 0x63, 0x75, 0x74, 0x30, 0x31, 0x8D, 0x59, 0x83, 0xD5, 0x00, 0x00, 0x00, 0x00,
    0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x58, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x4B, 0x67, 0x48, 0x20, 0x00, 0x01, 0x00};

static core_str_t side_name(void) {
    return core_str_from_cstr("events.cut");
}

static void store_le(unsigned char *where, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) where[index] = (unsigned char)((value >> (8u * index)) & 0xFFu);
}

static rawfile_rc open_fresh(bool read_only, rawfile_opened *opened) {
    static rawfile_guard guard;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    guard.poisoned = false;
    args.read_only = read_only;
    g_visits.count = 0;
    return rawfile_open(&g_file, &args, opened);
}

static bool read_side(void) {
    return side_read(fixture_port(), side_name(), &g_walk);
}

static bool make_torn_file(uint32_t torn) {
    if (!fixture_start() || !fixture_make_file(&g_file, 2, 1)) return false;
    if (fixture_put_events(g_tail, TAIL_CAP, 3, 2) == 0) return false;
    return fixture_append_raw(g_tail, torn) && side_snapshot(fixture_port(), fixture_name());
}

static bool make_fresh_with_tail(uint32_t groups, uint32_t tail) {
    uint32_t used = 0;
    uint32_t size = 1;
    if (!fixture_start() || !fixture_make_file(&g_file, groups, 2)) return false;
    while (used < tail && size > 0) {
        size = fixture_put_sized(g_tail + used, TAIL_CAP - used, 100u + used, BIG_LEN);
        used += size;
    }
    return used >= tail && fixture_append_raw(g_tail, tail) && side_snapshot(fixture_port(), fixture_name());
}

static void check_saved_cut(ctest_t *test, uint64_t cut_at, uint64_t torn) {
    rawfile_opened opened;
    CHECK_EQ_U64(test, open_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, torn);
    CHECK(test, opened.saved);
    CHECK_EQ_U64(test, opened.saved_at, 0);
    CHECK_EQ_U64(test, fixture_size(), cut_at);
    CHECK(test, read_side());
    CHECK_EQ_U64(test, g_walk.count, 1);
    CHECK_EQ_U64(test, g_walk.skipped, 0);
    CHECK_EQ_U64(test, side_copies(&g_walk, cut_at, torn), 1);
    CHECK(test, side_keeps_every_byte(fixture_port(), fixture_name(), side_name()));
}

static void check_refused(ctest_t *test, bool read_only) {
    rawfile_opened opened;
    uint64_t steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, open_fresh(read_only, &opened), RAWFILE_CORRUPT);
    CHECK(test, !opened.saved);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, !fixture_exists(side_name()));
    CHECK_EQ_U64(test, fixture_size(), side_snapshot_size());
    CHECK(test, side_keeps_every_byte(fixture_port(), fixture_name(), side_name()));
}

static void t_side_record_vector(ctest_t *test) {
    unsigned char header[64];
    memset(header, 0, sizeof header);
    memcpy(header, "SIMPLEEV", 8);
    store_le(header + 8, 1, 4);
    store_le(header + 12, 64, 4);
    store_le(header + 16, FIXTURE_GROUP_MAX, 4);
    store_le(header + 20, 16, 4);
    store_le(header + 24, 0x0123456789ABCDEFu, 8);
    store_le(header + 60, vector_header_crc, 4);
    for (uint32_t index = 0; index < VECTOR_TAIL; index++) g_tail[index] = (unsigned char)(0xA0u + index);
    CHECK(test, fixture_start() && fixture_replace_raw(header, sizeof header));
    CHECK(test, fixture_append_raw(g_tail, VECTOR_TAIL));
    CHECK(test, side_snapshot(fixture_port(), fixture_name()));
    check_saved_cut(test, 64, VECTOR_TAIL);
    CHECK_EQ_U64(test, g_walk.size, SIDE_HEAD_BYTES + VECTOR_TAIL);
    CHECK_EQ_MEM(test, side_file_bytes(), SIDE_HEAD_BYTES, vector_head, SIDE_HEAD_BYTES);
    CHECK_EQ_MEM(test, side_file_bytes() + SIDE_HEAD_BYTES, VECTOR_TAIL, g_tail, VECTOR_TAIL);
}

static void t_torn_tail_is_saved_before_the_cut(ctest_t *test) {
    const side_record *record = &g_walk.records[0];
    uint16_t mode = 0;
    CHECK(test, make_torn_file(TORN));
    check_saved_cut(test, OLD_END, TORN);
    CHECK_EQ_U64(test, record->start, 0);
    CHECK_EQ_U64(test, record->offset, OLD_END);
    CHECK_EQ_U64(test, record->length, TORN);
    CHECK_EQ_U64(test, record->file_size, OLD_END + TORN);
    CHECK_EQ_U64(test, record->header_crc, side_crc32c(side_snapshot_bytes(), 64));
    CHECK_EQ_U64(test, record->group_max, FIXTURE_GROUP_MAX);
    CHECK_EQ_MEM(test, side_file_bytes(), 8, "rawcut01", 8);
    CHECK(test, simfs_mode(fixture_fs(), side_name(), &mode));
    CHECK_EQ_U64(test, mode, RAWFILE_FILE_MODE);
    CHECK_EQ_U64(test, g_visits.count, 2);
}

static void t_a_second_cut_appends_a_second_record(ctest_t *test) {
    rawfile_opened opened;
    uint64_t first_size;
    CHECK(test, make_torn_file(TORN));
    check_saved_cut(test, OLD_END, TORN);
    first_size = g_walk.size;
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 1), RAWFILE_OK);
    CHECK(test, fixture_put_events(g_tail, TAIL_CAP, 4, 1) > 0 && fixture_append_raw(g_tail, 30));
    CHECK(test, side_snapshot(fixture_port(), fixture_name()));
    CHECK_EQ_U64(test, open_fresh(false, &opened), RAWFILE_OK);
    CHECK(test, opened.saved);
    CHECK_EQ_U64(test, opened.saved_at, first_size);
    CHECK_EQ_U64(test, opened.torn_bytes, 30);
    CHECK(test, read_side());
    CHECK_EQ_U64(test, g_walk.count, 2);
    CHECK_EQ_U64(test, g_walk.records[1].start, first_size);
    CHECK_EQ_U64(test, side_copies(&g_walk, OLD_END + FIXTURE_EVENT_BYTES + 40, 30), 1);
    CHECK_EQ_U64(test, g_walk.records[0].length, TORN);
    CHECK(test, side_keeps_every_byte(fixture_port(), fixture_name(), side_name()));
}

static void t_read_only_open_writes_no_side_file(ctest_t *test) {
    rawfile_opened opened;
    uint64_t steps;
    CHECK(test, make_torn_file(TORN));
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, open_fresh(true, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, TORN);
    CHECK(test, !opened.saved);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, !fixture_exists(side_name()));
    CHECK_EQ_U64(test, fixture_size(), OLD_END + TORN);
}

static void t_a_clean_file_writes_no_side_file(ctest_t *test) {
    rawfile_opened opened;
    uint64_t steps;
    CHECK(test, make_torn_file(0));
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, open_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, 0);
    CHECK(test, !opened.saved);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()), steps);
    CHECK(test, !fixture_exists(side_name()));
}

static void t_no_commit_and_more_than_a_first_group_is_corrupt(ctest_t *test) {
    CHECK(test, make_fresh_with_tail(0, RAWFILE_FIRST_GROUP_MAX + 1));
    CHECK_EQ_U64(test, fixture_size(), 64 + 32825);
    check_refused(test, true);
    check_refused(test, false);
}

static void t_a_torn_first_group_is_cut_and_saved(ctest_t *test) {
    CHECK(test, make_fresh_with_tail(0, RAWFILE_FIRST_GROUP_MAX));
    CHECK_EQ_U64(test, fixture_size(), 64 + 32824);
    check_saved_cut(test, 64, RAWFILE_FIRST_GROUP_MAX);
    CHECK(test, make_fresh_with_tail(0, RAWFILE_FIRST_GROUP_MAX - 1));
    check_saved_cut(test, 64, RAWFILE_FIRST_GROUP_MAX - 1);
}

static void t_first_group_bound_does_not_apply_after_a_verifying_commit(ctest_t *test) {
    uint64_t committed = 64 + 2 * FIXTURE_EVENT_BYTES + 40;
    for (uint32_t tail = RAWFILE_FIRST_GROUP_MAX - 1; tail <= RAWFILE_FIRST_GROUP_MAX + 1; tail++) {
        CHECK(test, make_fresh_with_tail(1, tail));
        check_saved_cut(test, committed, tail);
        CHECK_EQ_U64(test, g_visits.count, 2);
    }
}

static bool reseal_header(void) {
    unsigned char header[64];
    if (!fixture_read(0, header, sizeof header)) return false;
    header[24] ^= 0x01u;
    store_le(header + 60, side_crc32c(header, 60), 4);
    return fixture_write_at(0, header, sizeof header) && side_snapshot(fixture_port(), fixture_name());
}

static void t_replaced_header_is_corrupt_above_a_first_group_and_saved_below(ctest_t *test) {
    uint64_t size;
    CHECK(test, fixture_start() && fixture_make_file(&g_file, LONG_GROUPS, LONG_PER_GROUP));
    CHECK(test, reseal_header());
    CHECK(test, fixture_size() - 64 > RAWFILE_FIRST_GROUP_MAX);
    check_refused(test, true);
    check_refused(test, false);
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 2, 1));
    CHECK(test, reseal_header());
    size = fixture_size();
    check_saved_cut(test, 64, size - 64);
    CHECK_EQ_U64(test, g_visits.count, 0);
}

static void t_a_failed_truncate_after_the_save_poisons_as_before(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, &g_visits);
    CHECK(test, make_torn_file(TORN));
    CHECK(test, fixture_fault(SIMFS_FAULT_FSYNC_IO, 4));
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_IO);
    CHECK_EQ_U64(test, guard.poisoned, true);
    CHECK_EQ_U64(test, opened.saved, true);
    CHECK_EQ_U64(test, rawfile_is_open(&g_file), false);
    CHECK_EQ_U64(test, fixture_exists(core_str_from_cstr("events.poisoned")), true);
    CHECK_EQ_U64(test, fixture_size(), OLD_END + TORN);
    CHECK_EQ_U64(test, read_side(), true);
    CHECK_EQ_U64(test, side_copies(&g_walk, OLD_END, TORN), 1);
    CHECK_EQ_U64(test, open_fresh(false, &opened), RAWFILE_POISONED);
    CHECK_EQ_U64(test, open_fresh(true, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.poisoned, true);
    CHECK_EQ_U64(test, opened.torn_bytes, TORN);
    CHECK_EQ_U64(test, rawfile_unpoison(fixture_port(), fixture_name()), RAWFILE_OK);
    CHECK_EQ_U64(test, open_fresh(false, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.saved_at, g_walk.size);
    CHECK_EQ_U64(test, fixture_size(), OLD_END);
    CHECK(test, read_side());
    CHECK_EQ_U64(test, side_copies(&g_walk, OLD_END, TORN), 2);
    CHECK(test, side_keeps_every_byte(fixture_port(), fixture_name(), side_name()));
}

CTEST_SUITE("rawfile_cut", {"side_record_vector", t_side_record_vector},
            {"torn_tail_is_saved_before_the_cut", t_torn_tail_is_saved_before_the_cut},
            {"a_second_cut_appends_a_second_record", t_a_second_cut_appends_a_second_record},
            {"read_only_open_writes_no_side_file", t_read_only_open_writes_no_side_file},
            {"a_clean_file_writes_no_side_file", t_a_clean_file_writes_no_side_file},
            {"no_commit_and_more_than_a_first_group_is_corrupt", t_no_commit_and_more_than_a_first_group_is_corrupt},
            {"a_torn_first_group_is_cut_and_saved", t_a_torn_first_group_is_cut_and_saved},
            {"first_group_bound_does_not_apply_after_a_verifying_commit",
             t_first_group_bound_does_not_apply_after_a_verifying_commit},
            {"replaced_header_is_corrupt_above_a_first_group_and_saved_below",
             t_replaced_header_is_corrupt_above_a_first_group_and_saved_below},
            {"a_failed_truncate_after_the_save_poisons_as_before", t_a_failed_truncate_after_the_save_poisons_as_before})
