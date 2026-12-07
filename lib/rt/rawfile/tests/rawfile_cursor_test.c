#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

enum { WINDOW_BYTES = 3 * RAWFILE_MIN_WINDOW_BYTES, MAX_READ = 128, BIG_LEN = 40000, GROUP_BYTES = 184 };

typedef struct cursor_reads {
    fixture_visit records[MAX_READ];
    uint32_t count;
    rawfile_rc last;
} cursor_reads;

static rawfile g_file;
static fixture_visits g_visits;
static cursor_reads g_reads;
static _Alignas(8) unsigned char g_window[WINDOW_BYTES];

static void read_from(uint64_t offset, uint32_t window_cap) {
    rawfile_cursor cursor;
    rawfile_record record;
    g_reads.count = 0;
    g_reads.last = RAWFILE_ARG;
    if (!rawfile_cursor_init(&cursor, g_window, window_cap, offset)) return;
    while ((g_reads.last = rawfile_next(&g_file, &cursor, &record)) == RAWFILE_OK && g_reads.count < MAX_READ) {
        g_reads.records[g_reads.count].offset = record.offset;
        g_reads.records[g_reads.count].group = record.group;
        g_reads.records[g_reads.count].seq = record.head.seq;
        g_reads.records[g_reads.count].size = record.size;
        g_reads.records[g_reads.count].type = record.type;
        g_reads.count++;
    }
}

static bool reads_equal_visits(void) {
    uint32_t index;
    if (g_reads.count != g_visits.count) return false;
    for (index = 0; index < g_reads.count; index++) {
        const fixture_visit *read = &g_reads.records[index];
        const fixture_visit *visit = &g_visits.visits[index];
        if (read->offset != visit->offset || read->group != visit->group || read->seq != visit->seq) return false;
        if (read->size != visit->size || read->type != visit->type) return false;
    }
    return true;
}

static rawfile_rc reopen(void) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    memset(&g_visits, 0, sizeof g_visits);
    return fixture_open(&g_file, &guard, &g_visits, &opened);
}

static void t_cursor_init_refuses_bad_arguments(ctest_t *test) {
    rawfile_cursor cursor;
    CHECK(test, !rawfile_cursor_init(NULL, g_window, WINDOW_BYTES, 64));
    CHECK(test, !rawfile_cursor_init(&cursor, NULL, WINDOW_BYTES, 64));
    CHECK(test, !rawfile_cursor_init(&cursor, g_window + 2, WINDOW_BYTES - 8, 64));
    CHECK(test, !rawfile_cursor_init(&cursor, g_window, RAWFILE_MIN_WINDOW_BYTES - 1, 64));
    CHECK(test, rawfile_cursor_init(&cursor, g_window, RAWFILE_MIN_WINDOW_BYTES, 136));
    CHECK(test, cursor.window == g_window);
    CHECK_EQ_U64(test, cursor.window_cap, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, cursor.window_bytes, 0);
    CHECK_EQ_U64(test, cursor.offset, 136);
}

static void t_next_reads_every_committed_record_as_open_visits_it(ctest_t *test) {
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 3, 2));
    CHECK_EQ_U64(test, reopen(), RAWFILE_OK);
    read_from(64, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_END);
    CHECK_EQ_U64(test, g_reads.count, 6);
    CHECK(test, reads_equal_visits());
    read_from(64, WINDOW_BYTES);
    CHECK(test, reads_equal_visits());
    read_from(rawfile_synced_end(&g_file), WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_END);
    CHECK_EQ_U64(test, g_reads.count, 0);
}

static void t_next_gives_the_starting_offset_as_group_until_a_commit(ctest_t *test) {
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 2, 2));
    read_from(64 + FIXTURE_EVENT_BYTES, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.count, 3);
    CHECK_EQ_U64(test, g_reads.records[0].group, 64 + FIXTURE_EVENT_BYTES);
    CHECK_EQ_U64(test, g_reads.records[0].seq, 2);
    CHECK_EQ_U64(test, g_reads.records[1].group, 64 + GROUP_BYTES);
    CHECK_EQ_U64(test, g_reads.records[2].group, 64 + GROUP_BYTES);
    read_from(64 + GROUP_BYTES - 40, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.count, 2);
    CHECK_EQ_U64(test, g_reads.records[0].group, 64 + GROUP_BYTES);
}

static void t_next_stops_at_the_synced_end(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 2, 2));
    CHECK(test, fixture_append_raw(fixture_group_area(), 2 * FIXTURE_EVENT_BYTES));
    args.read_only = true;
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.torn_bytes, 2 * FIXTURE_EVENT_BYTES);
    read_from(64, WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_END);
    CHECK_EQ_U64(test, g_reads.count, 4);
}

static void t_next_sees_a_group_committed_after_it_reached_the_end(ctest_t *test) {
    rawfile_cursor cursor;
    rawfile_record record;
    uint32_t count = 0;
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 1, 2));
    CHECK(test, rawfile_cursor_init(&cursor, g_window, WINDOW_BYTES, 64));
    while (rawfile_next(&g_file, &cursor, &record) == RAWFILE_OK) count++;
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, &record), RAWFILE_OK);
    CHECK_EQ_U64(test, record.head.seq, 3);
    CHECK_EQ_U64(test, record.group, 64 + GROUP_BYTES);
    while (rawfile_next(&g_file, &cursor, &record) == RAWFILE_OK) count++;
    CHECK_EQ_U64(test, count, 4);
    CHECK_EQ_U64(test, cursor.offset, rawfile_synced_end(&g_file));
}

static bool make_big_groups(void) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    unsigned char *area = fixture_group_area();
    uint32_t used = 0;
    uint32_t index;
    args.group_max = FIXTURE_BIG_GROUP_MAX;
    if (!fixture_start() || rawfile_open(&g_file, &args, &opened) != RAWFILE_OK) return false;
    if (fixture_commit(&g_file, 1, 2) != RAWFILE_OK) return false;
    for (index = 0; index < 3; index++) {
        used += fixture_put_sized(area + used, FIXTURE_BUFFER_BYTES - used, 3 + index, BIG_LEN);
    }
    used += fixture_put_sized(area + used, FIXTURE_BUFFER_BYTES - used, 6, EV_MAX_PAYLOAD_BYTES);
    used += fixture_put_sized(area + used, FIXTURE_BUFFER_BYTES - used, 7, 8);
    if (rawfile_commit(&g_file, area, used, FIXTURE_BUFFER_BYTES) != RAWFILE_OK) return false;
    return fixture_commit(&g_file, 8, 2) == RAWFILE_OK;
}

static void t_next_reads_a_group_larger_than_its_window(ctest_t *test) {
    CHECK(test, make_big_groups());
    CHECK_EQ_U64(test, reopen(), RAWFILE_OK);
    CHECK_EQ_U64(test, g_visits.count, 9);
    read_from(64, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_END);
    CHECK(test, reads_equal_visits());
    read_from(64, RAWFILE_MIN_WINDOW_BYTES + 8);
    CHECK(test, reads_equal_visits());
    read_from(64, WINDOW_BYTES);
    CHECK(test, reads_equal_visits());
    CHECK_EQ_U64(test, g_reads.records[5].size, RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + EV_MAX_PAYLOAD_BYTES);
    CHECK_EQ_U64(test, g_reads.records[6].group, g_reads.records[2].group);
}

static void t_next_refuses_null_arguments_and_a_closed_file(ctest_t *test) {
    rawfile_cursor cursor;
    rawfile_record record;
    memset(&cursor, 0, sizeof cursor);
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 1, 1));
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, &record), RAWFILE_ARG);
    CHECK(test, rawfile_cursor_init(&cursor, g_window, WINDOW_BYTES, 64));
    CHECK_EQ_U64(test, rawfile_next(NULL, &cursor, &record), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_next(&g_file, NULL, &record), RAWFILE_ARG);
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, NULL), RAWFILE_ARG);
    rawfile_close(&g_file);
    CHECK_EQ_U64(test, rawfile_next(&g_file, &cursor, &record), RAWFILE_CLOSED);
}

static void t_next_reports_a_damaged_record_as_corrupt(ctest_t *test) {
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 3, 2));
    CHECK(test, fixture_flip(64 + GROUP_BYTES + 60));
    read_from(64, WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.count, 2);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_CORRUPT);
    CHECK(test, fixture_flip(64 + GROUP_BYTES + 60));
    CHECK(test, fixture_flip(64 + GROUP_BYTES + 5));
    read_from(64, RAWFILE_MIN_WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.count, 2);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_CORRUPT);
}

static void t_next_reports_a_commit_with_another_value_as_corrupt(ctest_t *test) {
    unsigned char commit[40];
    _Alignas(8) unsigned char sealed[40];
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 2, 2));
    CHECK(test, fixture_read(64 + GROUP_BYTES - 40, commit, 40));
    memcpy(sealed, commit, 40);
    sealed[32] ^= 0x01u;
    CHECK(test, rawfile_seal(sealed, 40));
    CHECK(test, fixture_write_at(64 + GROUP_BYTES - 40, sealed, 40));
    read_from(64, WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, g_reads.count, 2);
}

static void t_next_reports_a_failed_read_as_io(ctest_t *test) {
    CHECK(test, fixture_start() && fixture_make_file(&g_file, 2, 2));
    CHECK(test, fixture_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, !fixture_append_raw(g_window, 8));
    read_from(64, WINDOW_BYTES);
    CHECK_EQ_U64(test, g_reads.last, RAWFILE_IO);
    CHECK_EQ_U64(test, g_reads.count, 0);
}

CTEST_SUITE("rawfile_cursor",
            {"cursor_init_refuses_bad_arguments", t_cursor_init_refuses_bad_arguments},
            {"next_reads_every_committed_record_as_open_visits_it",
             t_next_reads_every_committed_record_as_open_visits_it},
            {"next_gives_the_starting_offset_as_group_until_a_commit",
             t_next_gives_the_starting_offset_as_group_until_a_commit},
            {"next_stops_at_the_synced_end", t_next_stops_at_the_synced_end},
            {"next_sees_a_group_committed_after_it_reached_the_end",
             t_next_sees_a_group_committed_after_it_reached_the_end},
            {"next_reads_a_group_larger_than_its_window", t_next_reads_a_group_larger_than_its_window},
            {"next_refuses_null_arguments_and_a_closed_file", t_next_refuses_null_arguments_and_a_closed_file},
            {"next_reports_a_damaged_record_as_corrupt", t_next_reports_a_damaged_record_as_corrupt},
            {"next_reports_a_commit_with_another_value_as_corrupt",
             t_next_reports_a_commit_with_another_value_as_corrupt},
            {"next_reports_a_failed_read_as_io", t_next_reports_a_failed_read_as_io})
