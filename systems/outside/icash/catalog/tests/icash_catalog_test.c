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
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/catalog/icash_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {ICASH_STARTED, 4096, &icash_started_entry}, {ICASH_ENDED, 4097, &icash_ended_entry},
    {ICASH_PARSE_NEXT, 4098, &icash_parse_next_entry}, {ICASH_PULL_AGAIN, 4099, &icash_pull_again_entry},
    {ICASH_UNSURE, 4100, &icash_unsure_entry}, {ICASH_CLOCK_TICK, 4101, &clock_tick_entry},
    {ICASH_IO_BLOB_STORED, 4102, &io_blob_stored_entry}, {ICASH_OUTCALL_WANT, 4103, &outcall_want_entry},
    {ICASH_OUTCALL_GO, 4104, &outcall_go_entry}, {ICASH_OUTCALL_RESULT, 4105, &outcall_result_entry},
    {ICASH_OUTCALL_DONE, 4106, &outcall_done_entry}, {ICASH_OUTCALL_REQUEST, 4107, &outcall_request_entry},
    {ICASH_OUTCALL_ANSWERED, 4108, &outcall_answered_entry}, {ICASH_LISTED, 4109, &icash_listed_entry},
    {ICASH_QUEUED, 4110, &icash_queued_entry}, {ICASH_REFUSAL_TEXT, 4111, &icash_refusal_text_entry},
    {ICASH_PARSE_SLICE, 4112, &icash_parse_slice_entry},
    {ICASH_CLOCK_WAKE, 4113, &clock_wake_entry},
    {ICASH_TILLS_SET, 4114, &icash_tills_set_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= icash_lock_len; position++) {
        bool starts_line = position == 0 || icash_lock[position - 1] == '\n';
        if (starts_line && memcmp(icash_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_outside_icash_in_scope_one(ctest_t *test) {
    CHECK_EQ_STR(test, icash_catalog.name, "outside.icash");
    CHECK_EQ_U64(test, icash_catalog.scope, 1);
    CHECK_EQ_U64(test, icash_catalog.entry_count, ICASH_ENTRY_COUNT);
    CHECK_EQ_U64(test, icash_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, icash_catalog.library_count, ICASH_LIBRARY_COUNT);
}

static void t_lists_clock_io_and_outcall_in_that_order(ctest_t *test) {
    CHECK(test, icash_catalog.libraries[0] == &clock_library);
    CHECK(test, icash_catalog.libraries[1] == &io_library);
    CHECK(test, icash_catalog.libraries[2] == &outcall_library);
}

static void t_only_the_blob_stored_entry_of_io_is_listed(ctest_t *test) {
    for (size_t index = 0; index < icash_catalog.entry_count; index++) {
        CHECK(test, icash_catalog.entries[index] != &io_line_entry);
        CHECK(test, icash_catalog.entries[index] != &io_blob_part_entry);
        CHECK(test, icash_catalog.entries[index] != &io_blob_close_entry);
    }
    CHECK(test, evcat_entry(&icash_catalog, ICASH_IO_BLOB_STORED) == &io_blob_stored_entry);
}

static void t_every_outcall_entry_is_listed(ctest_t *test) {
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_WANT) == &outcall_want_entry);
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_GO) == &outcall_go_entry);
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_RESULT) == &outcall_result_entry);
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_DONE) == &outcall_done_entry);
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_REQUEST) == &outcall_request_entry);
    CHECK(test, evcat_entry(&icash_catalog, ICASH_OUTCALL_ANSWERED) == &outcall_answered_entry);
}

static void t_the_own_records_come_first_in_the_design_order(ctest_t *test) {
    const char *const names[ICASH_OWN_COUNT] = {"icash.started", "icash.ended", "icash.parse_next", "icash.pull_again",
                                                "icash.unsure"};
    for (size_t index = 0; index < ICASH_OWN_COUNT; index++)
        CHECK_EQ_STR(test, icash_catalog.entries[index]->name, names[index]);
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 1 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&icash_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, icash_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&icash_catalog, 4115) == NULL);
    CHECK(test, evcat_entry(&icash_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&icash_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 outside.icash 1\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_nineteen_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 19 4e51d90ba79c8e8a23359cf8e9b7fc0e45492e306552a3517c90a0c12053703f\n"), 1);
    CHECK(test, evcat_head(&icash_catalog, 19, head));
    CHECK(test, !evcat_head(&icash_catalog, 20, head));
}

static void t_the_appended_records_follow_the_libraries(ctest_t *test) {
    const char *const names[ICASH_APPENDED_COUNT] = {"icash.listed", "icash.queued", "icash.refusal_text",
                                                     "icash.parse_slice", "clock.wake", "icash.tills_set"};
    size_t first = ICASH_ENTRY_COUNT - ICASH_APPENDED_COUNT;
    CHECK_EQ_U64(test, first, 13);
    CHECK_EQ_U64(test, ICASH_ENTRY_COUNT, 19);
    for (size_t index = 0; index < ICASH_APPENDED_COUNT; index++)
        CHECK_EQ_STR(test, icash_catalog.entries[first + index]->name, names[index]);
    CHECK_EQ_U64(test, count_lines("12 outcall.answered 559e070fef5a70694ddf851e1cdb41a9fa8a2fdcb7630da424257b2cf830fff6\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 icash.started 1c03f9b0792fa3408ec06ebb854c3e9bb9e6e3d8adcae1277e4354142addb5f9\n"), 1);
}

CTEST_SUITE("icash_catalog",
            {"catalog_is_outside_icash_in_scope_one", t_catalog_is_outside_icash_in_scope_one},
            {"lists_clock_io_and_outcall_in_that_order", t_lists_clock_io_and_outcall_in_that_order},
            {"only_the_blob_stored_entry_of_io_is_listed", t_only_the_blob_stored_entry_of_io_is_listed},
            {"every_outcall_entry_is_listed", t_every_outcall_entry_is_listed},
            {"the_own_records_come_first_in_the_design_order", t_the_own_records_come_first_in_the_design_order},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_nineteen_hashes", t_lock_ends_with_the_head_of_nineteen_hashes},
            {"the_appended_records_follow_the_libraries", t_the_appended_records_follow_the_libraries})
