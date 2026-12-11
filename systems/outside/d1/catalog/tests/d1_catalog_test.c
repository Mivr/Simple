#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/catalog/d1_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {D1_STARTED, 8192, &d1_started_entry}, {D1_ENDED, 8193, &d1_ended_entry},
    {D1_PARSE_NEXT, 8194, &d1_parse_next_entry}, {D1_PULL_AGAIN, 8195, &d1_pull_again_entry},
    {D1_UNSURE, 8196, &d1_unsure_entry}, {D1_CLOCK_TICK, 8197, &clock_tick_entry},
    {D1_IO_BLOB_STORED, 8198, &io_blob_stored_entry}, {D1_OUTCALL_WANT, 8199, &outcall_want_entry},
    {D1_OUTCALL_GO, 8200, &outcall_go_entry}, {D1_OUTCALL_RESULT, 8201, &outcall_result_entry},
    {D1_OUTCALL_DONE, 8202, &outcall_done_entry}, {D1_OUTCALL_REQUEST, 8203, &outcall_request_entry},
    {D1_OUTCALL_ANSWERED, 8204, &outcall_answered_entry}, {D1_PARSE_SLICE, 8205, &d1_parse_slice_entry},
    {D1_CLOCK_WAKE, 8206, &clock_wake_entry}, {D1_BRANDS_SET, 8207, &d1_brands_set_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= d1_lock_len; position++) {
        bool starts_line = position == 0 || d1_lock[position - 1] == '\n';
        if (starts_line && memcmp(d1_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_outside_d1_in_scope_two(ctest_t *test) {
    CHECK_EQ_STR(test, d1_catalog.name, "outside.d1");
    CHECK_EQ_U64(test, d1_catalog.scope, 2);
    CHECK_EQ_U64(test, d1_catalog.entry_count, D1_ENTRY_COUNT);
    CHECK_EQ_U64(test, d1_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, d1_catalog.library_count, D1_LIBRARY_COUNT);
}

static void t_lists_clock_io_and_outcall_in_that_order(ctest_t *test) {
    CHECK(test, d1_catalog.libraries[0] == &clock_library);
    CHECK(test, d1_catalog.libraries[1] == &io_library);
    CHECK(test, d1_catalog.libraries[2] == &outcall_library);
}

static void t_only_the_blob_stored_entry_of_io_is_listed(ctest_t *test) {
    for (size_t index = 0; index < d1_catalog.entry_count; index++) {
        CHECK(test, d1_catalog.entries[index] != &io_line_entry);
        CHECK(test, d1_catalog.entries[index] != &io_blob_part_entry);
        CHECK(test, d1_catalog.entries[index] != &io_blob_close_entry);
    }
    CHECK(test, evcat_entry(&d1_catalog, D1_IO_BLOB_STORED) == &io_blob_stored_entry);
}

static void t_every_outcall_entry_is_listed(ctest_t *test) {
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_WANT) == &outcall_want_entry);
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_GO) == &outcall_go_entry);
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_RESULT) == &outcall_result_entry);
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_DONE) == &outcall_done_entry);
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_REQUEST) == &outcall_request_entry);
    CHECK(test, evcat_entry(&d1_catalog, D1_OUTCALL_ANSWERED) == &outcall_answered_entry);
}

static void t_the_own_records_come_first_in_the_design_order(ctest_t *test) {
    const char *const names[D1_OWN_COUNT] = {"d1.started", "d1.ended", "d1.parse_next", "d1.pull_again",
                                                "d1.unsure"};
    for (size_t index = 0; index < D1_OWN_COUNT; index++)
        CHECK_EQ_STR(test, d1_catalog.entries[index]->name, names[index]);
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 2 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&d1_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, d1_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&d1_catalog, 8208) == NULL);
    CHECK(test, evcat_entry(&d1_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&d1_catalog, 3 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 outside.d1 2\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_sixteen_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 16 68b3134adedc9d68489a7aca04e9e27951409de0ed8595072558e5359c0b9ef0\n"), 1);
    CHECK(test, evcat_head(&d1_catalog, 16, head));
    CHECK(test, !evcat_head(&d1_catalog, 17, head));
}

static void t_the_appended_record_follows_the_libraries(ctest_t *test) {
    size_t first = D1_ENTRY_COUNT - D1_APPENDED_COUNT;
    CHECK_EQ_U64(test, first, 13);
    CHECK(test, d1_catalog.entries[first] == &d1_parse_slice_entry);
    CHECK_EQ_STR(test, d1_catalog.entries[first]->name, "d1.parse_slice");
    CHECK(test, d1_catalog.entries[first + 1] == &clock_wake_entry);
    CHECK(test, d1_catalog.entries[first + 2] == &d1_brands_set_entry);
    CHECK_EQ_STR(test, d1_catalog.entries[15]->name, "d1.brands_set");
}

CTEST_SUITE("d1_catalog",
            {"catalog_is_outside_d1_in_scope_two", t_catalog_is_outside_d1_in_scope_two},
            {"lists_clock_io_and_outcall_in_that_order", t_lists_clock_io_and_outcall_in_that_order},
            {"only_the_blob_stored_entry_of_io_is_listed", t_only_the_blob_stored_entry_of_io_is_listed},
            {"every_outcall_entry_is_listed", t_every_outcall_entry_is_listed},
            {"the_own_records_come_first_in_the_design_order", t_the_own_records_come_first_in_the_design_order},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_sixteen_hashes", t_lock_ends_with_the_head_of_sixteen_hashes},
            {"the_appended_record_follows_the_libraries", t_the_appended_record_follows_the_libraries})
