#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"

typedef struct inner_reader {
    rawfile *file;
    uint64_t seen_end;
    uint32_t cursor_records;
    rawfile_rc cursor_end;
} inner_reader;

static rawfile g_file;
static fixture_visits g_visits;
static _Alignas(8) unsigned char g_image[4096];
static _Alignas(8) unsigned char g_window[RAWFILE_MIN_WINDOW_BYTES];

static void store32(unsigned char *where, uint32_t value) {
    where[0] = (unsigned char)(value & 0xFFu);
    where[1] = (unsigned char)((value >> 8) & 0xFFu);
    where[2] = (unsigned char)((value >> 16) & 0xFFu);
    where[3] = (unsigned char)(value >> 24);
}

static rawfile_rc reopen(rawfile_opened *opened) {
    rawfile_guard guard = {false};
    return fixture_open(&g_file, &guard, &g_visits, opened);
}

static bool header_with(uint32_t where, unsigned char value, bool fix_crc) {
    if (!fixture_start() || !fixture_make_file(&g_file, 0, 0) || !fixture_read(0, g_image, 64)) return false;
    g_image[where] = value;
    if (fix_crc) store32(g_image + 60, rawfile_crc32c(g_image, 60));
    return fixture_replace_raw(g_image, 64);
}

static void t_open_visits_committed_groups_in_file_order(ctest_t *test) {
    rawfile_opened opened;
    uint32_t index;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 3, 2));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 6);
    CHECK_EQ_U64(test, opened.groups, 3);
    CHECK_EQ_U64(test, opened.end, 64 + 3 * (2 * FIXTURE_EVENT_BYTES + 40));
    CHECK_EQ_U64(test, opened.torn_bytes, 0);
    CHECK(test, !opened.created);
    CHECK_EQ_U64(test, g_visits.count, 6);
    for (index = 0; index < 6; index++) {
        uint64_t group = 64 + (index / 2) * (2 * FIXTURE_EVENT_BYTES + 40);
        CHECK_EQ_U64(test, g_visits.visits[index].type, RAWFILE_EVENT);
        CHECK_EQ_U64(test, g_visits.visits[index].seq, index + 1);
        CHECK_EQ_U64(test, g_visits.visits[index].group, group);
        CHECK_EQ_U64(test, g_visits.visits[index].offset, group + (index % 2) * FIXTURE_EVENT_BYTES);
    }
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), opened.end);
}

static void t_visit_returning_false_refuses_the_open(ctest_t *test) {
    rawfile_opened opened;
    uint64_t size;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 2, 2));
    CHECK(test, fixture_append_raw(fixture_group_area(), FIXTURE_EVENT_BYTES));
    size = fixture_size();
    g_visits.refuse_at = 3;
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_REFUSED);
    g_visits.refuse_at = 0;
    CHECK_EQ_U64(test, g_visits.count, 3);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, fixture_size(), size);
}

static bool read_inside(void *context, const rawfile_record *record) {
    inner_reader *reader = context;
    rawfile_cursor cursor;
    rawfile_record inner;
    rawfile_rc result;
    reader->seen_end = rawfile_synced_end(reader->file);
    reader->cursor_records = 0;
    if (!rawfile_cursor_init(&cursor, g_window, sizeof g_window, 64)) return false;
    while ((result = rawfile_next(reader->file, &cursor, &inner)) == RAWFILE_OK) reader->cursor_records++;
    reader->cursor_end = result;
    return record->type == RAWFILE_EVENT;
}

static void t_a_cursor_opened_inside_a_visit_reads_up_to_that_group(ctest_t *test) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    inner_reader reader = {&g_file, 0, 0, RAWFILE_OK};
    rawfile_open_args args = fixture_args(&guard, NULL);
    args.visit = read_inside;
    args.context = &reader;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 3, 2));
    CHECK_EQ_U64(test, rawfile_open(&g_file, &args, &opened), RAWFILE_OK);
    CHECK_EQ_U64(test, reader.seen_end, opened.end);
    CHECK_EQ_U64(test, reader.cursor_records, 6);
    CHECK_EQ_U64(test, reader.cursor_end, RAWFILE_END);
}

static void t_reopen_continues_group_numbers(ctest_t *test) {
    rawfile_opened opened;
    unsigned char number[8];
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 2, 1));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 3, 1), RAWFILE_OK);
    CHECK(test, fixture_read(64 + 2 * (FIXTURE_EVENT_BYTES + 40) + FIXTURE_EVENT_BYTES + 24, number, 8));
    CHECK_EQ_U64(test, number[0], 3);
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.groups, 3);
}

static void t_open_of_a_short_file_is_corrupt(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, fixture_replace_raw(g_image, 0));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(0, 'S', false));
    CHECK(test, fixture_replace_raw(g_image, 63));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK_EQ_U64(test, fixture_size(), 63);
    CHECK(test, !rawfile_is_open(&g_file));
}

static void t_open_of_a_bad_header_is_corrupt(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, header_with(0, 'X', true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(8, 2, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(12, 72, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(20, 24, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(40, 1, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(30, 1, false));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(61, 0xA5, false));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(30, 1, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
}

static void t_open_of_a_header_with_group_max_out_of_range_is_corrupt(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, header_with(16, 0x18, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(19, 0x04, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_CORRUPT);
    CHECK(test, header_with(18, 0x02, true));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, rawfile_group_max(&g_file), FIXTURE_GROUP_MAX + 0x10000);
}

static void t_open_reports_a_failed_read_as_io(ctest_t *test) {
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    CHECK(test, fixture_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, fixture_append_raw(g_image, 8) == false);
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_IO);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK(test, simfs_revive(fixture_fs()));
    CHECK_EQ_U64(test, reopen(&opened), RAWFILE_OK);
    CHECK_EQ_U64(test, opened.records, 1);
}

static void t_a_failed_open_closes_an_open_file(ctest_t *test) {
    rawfile_guard poisoned = {true};
    rawfile_opened opened;
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    CHECK(test, rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, fixture_open(&g_file, &poisoned, &g_visits, &opened), RAWFILE_POISONED);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, rawfile_commit(&g_file, fixture_group_area(), 0, 64), RAWFILE_CLOSED);
}

static void t_accessors_answer_for_null_and_closed_files(ctest_t *test) {
    CHECK(test, !rawfile_is_open(NULL));
    CHECK_EQ_U64(test, rawfile_synced_end(NULL), 0);
    CHECK_EQ_U64(test, rawfile_group_max(NULL), 0);
    rawfile_close(NULL);
    CHECK(test, fixture_start());
    CHECK(test, fixture_make_file(&g_file, 1, 1));
    rawfile_close(&g_file);
    CHECK(test, !rawfile_is_open(&g_file));
    CHECK_EQ_U64(test, rawfile_synced_end(&g_file), 64 + FIXTURE_EVENT_BYTES + 40);
    CHECK_EQ_U64(test, rawfile_group_max(&g_file), FIXTURE_GROUP_MAX);
    CHECK_EQ_U64(test, fixture_commit(&g_file, 2, 1), RAWFILE_CLOSED);
}

CTEST_SUITE("rawfile_walk",
            {"open_visits_committed_groups_in_file_order", t_open_visits_committed_groups_in_file_order},
            {"visit_returning_false_refuses_the_open", t_visit_returning_false_refuses_the_open},
            {"a_cursor_opened_inside_a_visit_reads_up_to_that_group",
             t_a_cursor_opened_inside_a_visit_reads_up_to_that_group},
            {"reopen_continues_group_numbers", t_reopen_continues_group_numbers},
            {"open_of_a_short_file_is_corrupt", t_open_of_a_short_file_is_corrupt},
            {"open_of_a_bad_header_is_corrupt", t_open_of_a_bad_header_is_corrupt},
            {"open_of_a_header_with_group_max_out_of_range_is_corrupt",
             t_open_of_a_header_with_group_max_out_of_range_is_corrupt},
            {"open_reports_a_failed_read_as_io", t_open_reports_a_failed_read_as_io},
            {"a_failed_open_closes_an_open_file", t_a_failed_open_closes_an_open_file},
            {"accessors_answer_for_null_and_closed_files", t_accessors_answer_for_null_and_closed_files})
