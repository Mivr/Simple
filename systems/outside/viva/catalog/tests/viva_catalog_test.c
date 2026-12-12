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
#include "systems/outside/viva/catalog/viva_catalog.h"
#include "systems/outside/viva/catalog/viva_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {VIVA_STARTED, 12288, &viva_started_entry},
    {VIVA_ENDED, 12289, &viva_ended_entry},
    {VIVA_PARSE_NEXT, 12290, &viva_parse_next_entry},
    {VIVA_PULL_AGAIN, 12291, &viva_pull_again_entry},
    {VIVA_UNSURE, 12292, &viva_unsure_entry},
    {VIVA_RAISE_REFUSED, 12293, &viva_raise_refused_entry},
    {VIVA_CLOCK_TICK, 12294, &clock_tick_entry},
    {VIVA_IO_BLOB_STORED, 12295, &io_blob_stored_entry},
    {VIVA_OUTCALL_WANT, 12296, &outcall_want_entry},
    {VIVA_OUTCALL_GO, 12297, &outcall_go_entry},
    {VIVA_OUTCALL_RESULT, 12298, &outcall_result_entry},
    {VIVA_OUTCALL_DONE, 12299, &outcall_done_entry},
    {VIVA_OUTCALL_REQUEST, 12300, &outcall_request_entry},
    {VIVA_OUTCALL_ANSWERED, 12301, &outcall_answered_entry},
    {VIVA_PARSE_SLICE, 12302, &viva_parse_slice_entry},
    {VIVA_CLOCK_WAKE, 12303, &clock_wake_entry},
    {VIVA_CONFIG_SET, 12304, &viva_config_set_entry},
    {VIVA_ACCOUNT_SET, 12305, &viva_account_set_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= viva_lock_len; position++) {
        bool starts_line = position == 0 || viva_lock[position - 1] == '\n';
        if (starts_line && memcmp(viva_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_outside_viva_in_scope_three(ctest_t *test) {
    CHECK_EQ_STR(test, viva_catalog.name, "outside.viva");
    CHECK_EQ_U64(test, viva_catalog.scope, 3);
    CHECK_EQ_U64(test, viva_catalog.entry_count, VIVA_ENTRY_COUNT);
    CHECK_EQ_U64(test, viva_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, viva_catalog.library_count, VIVA_LIBRARY_COUNT);
}

static void t_lists_clock_io_and_outcall_in_that_order(ctest_t *test) {
    CHECK(test, viva_catalog.libraries[0] == &clock_library);
    CHECK(test, viva_catalog.libraries[1] == &io_library);
    CHECK(test, viva_catalog.libraries[2] == &outcall_library);
}

static void t_only_the_blob_stored_entry_of_io_is_listed(ctest_t *test) {
    for (size_t index = 0; index < viva_catalog.entry_count; index++) {
        CHECK(test, viva_catalog.entries[index] != &io_line_entry);
        CHECK(test, viva_catalog.entries[index] != &io_blob_part_entry);
        CHECK(test, viva_catalog.entries[index] != &io_blob_close_entry);
    }
    CHECK(test, evcat_entry(&viva_catalog, VIVA_IO_BLOB_STORED) == &io_blob_stored_entry);
}

static void t_every_outcall_entry_is_listed(ctest_t *test) {
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_WANT) == &outcall_want_entry);
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_GO) == &outcall_go_entry);
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_RESULT) == &outcall_result_entry);
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_DONE) == &outcall_done_entry);
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_REQUEST) == &outcall_request_entry);
    CHECK(test, evcat_entry(&viva_catalog, VIVA_OUTCALL_ANSWERED) == &outcall_answered_entry);
}

static void t_the_own_records_come_first_in_the_design_order(ctest_t *test) {
    const char *const names[VIVA_OWN_COUNT] = {"viva.started", "viva.ended", "viva.parse_next", "viva.pull_again",
                                                "viva.unsure", "viva.raise_refused"};
    for (size_t index = 0; index < VIVA_OWN_COUNT; index++)
        CHECK_EQ_STR(test, viva_catalog.entries[index]->name, names[index]);
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 3 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&viva_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, viva_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&viva_catalog, 12306) == NULL);
    CHECK(test, evcat_entry(&viva_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&viva_catalog, 4 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 outside.viva 3\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_eighteen_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 18 883dca0a25f0468d736a4e3d19c5b8cdad8521b4629526a4ba7120dd3e81a088\n"), 1);
    CHECK(test, evcat_head(&viva_catalog, 18, head));
    CHECK(test, !evcat_head(&viva_catalog, 19, head));
}

static void t_the_appended_record_follows_the_libraries(ctest_t *test) {
    size_t first = VIVA_ENTRY_COUNT - VIVA_APPENDED_COUNT;
    CHECK_EQ_U64(test, first, 14);
    CHECK(test, viva_catalog.entries[first] == &viva_parse_slice_entry);
    CHECK_EQ_STR(test, viva_catalog.entries[first]->name, "viva.parse_slice");
    CHECK(test, viva_catalog.entries[first + 1] == &clock_wake_entry);
    CHECK(test, viva_catalog.entries[first + 2] == &viva_config_set_entry);
    CHECK_EQ_STR(test, viva_catalog.entries[16]->name, "viva.config_set");
    CHECK(test, viva_catalog.entries[first + 3] == &viva_account_set_entry);
    CHECK_EQ_STR(test, viva_catalog.entries[17]->name, "viva.account_set");
}

CTEST_SUITE("viva_catalog",
            {"catalog_is_outside_viva_in_scope_three", t_catalog_is_outside_viva_in_scope_three},
            {"lists_clock_io_and_outcall_in_that_order", t_lists_clock_io_and_outcall_in_that_order},
            {"only_the_blob_stored_entry_of_io_is_listed", t_only_the_blob_stored_entry_of_io_is_listed},
            {"every_outcall_entry_is_listed", t_every_outcall_entry_is_listed},
            {"the_own_records_come_first_in_the_design_order", t_the_own_records_come_first_in_the_design_order},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_eighteen_hashes", t_lock_ends_with_the_head_of_eighteen_hashes},
            {"the_appended_record_follows_the_libraries", t_the_appended_record_follows_the_libraries})
