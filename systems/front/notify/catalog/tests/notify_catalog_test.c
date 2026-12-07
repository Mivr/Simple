#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/front/notify/catalog/notify_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {NOTIFY_RAISE, 8192, &notify_raise_entry}, {NOTIFY_OPENED, 8193, &notify_opened_entry},
    {NOTIFY_REJECTED, 8194, &notify_rejected_entry}, {NOTIFY_REFUSED, 8195, &notify_refused_entry},
    {NOTIFY_DONE, 8196, &notify_done_entry}, {NOTIFY_MARK_DONE, 8197, &notify_mark_done_entry},
    {NOTIFY_ANSWERED, 8198, &notify_answered_entry}, {NOTIFY_IMPORTED_CALL, 8199, &notify_imported_call_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= notify_lock_len; position++) {
        bool starts_line = position == 0 || notify_lock[position - 1] == '\n';
        if (starts_line && memcmp(notify_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_front_notify_in_scope_two(ctest_t *test) {
    CHECK_EQ_STR(test, notify_catalog.name, "front.notify");
    CHECK_EQ_U64(test, notify_catalog.scope, 2);
    CHECK_EQ_U64(test, notify_catalog.entry_count, NOTIFY_ENTRY_COUNT);
    CHECK_EQ_U64(test, notify_catalog.entry_count, EXPECTED_COUNT);
}

static void t_the_catalog_lists_no_library(ctest_t *test) {
    CHECK_EQ_U64(test, notify_catalog.library_count, NOTIFY_LIBRARY_COUNT);
    CHECK_EQ_U64(test, notify_catalog.library_count, 0);
    CHECK(test, notify_catalog.libraries == NULL);
}

static void t_no_library_or_foreign_kind_is_listed(ctest_t *test) {
    for (size_t index = 0; index < notify_catalog.entry_count; index++) {
        CHECK(test, strncmp(notify_catalog.entries[index]->name, "notify.", 7) == 0);
        CHECK(test, notify_catalog.entries[index] != &call_request_4_entry);
        CHECK(test, notify_catalog.entries[index] != &call_reply_entry);
        CHECK(test, notify_catalog.entries[index] != &call_asked_entry);
    }
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 2 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&notify_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, notify_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&notify_catalog, NOTIFY_IMPORTED_CALL + 1) == NULL);
    CHECK(test, evcat_entry(&notify_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&notify_catalog, 3 * EV_SCOPE_KINDS) == NULL);
}

static void t_refused_is_internal_and_rejected_is_external(ctest_t *test) {
    CHECK_EQ_I64(test, notify_refused_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, notify_rejected_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_refused_entry.use, EV_CONSUMED);
    CHECK_EQ_STR(test, notify_refused_entry.name, "notify.refused");
}

static void t_the_raiser_facing_entries_are_the_external_ones(ctest_t *test) {
    CHECK_EQ_I64(test, notify_raise_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_opened_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_rejected_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, notify_refused_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, notify_done_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, notify_mark_done_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, notify_answered_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, notify_imported_call_entry.border, EV_INTERNAL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 front.notify 2\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_eight_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 8 95135acf72392f492577196a38b06f99a6129689bf32afa8bcf2cc886b56db82\n"), 1);
    CHECK(test, evcat_head(&notify_catalog, 8, head));
    CHECK(test, !evcat_head(&notify_catalog, 9, head));
}

CTEST_SUITE("notify_catalog",
            {"catalog_is_front_notify_in_scope_two", t_catalog_is_front_notify_in_scope_two},
            {"the_catalog_lists_no_library", t_the_catalog_lists_no_library},
            {"no_library_or_foreign_kind_is_listed", t_no_library_or_foreign_kind_is_listed},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"refused_is_internal_and_rejected_is_external", t_refused_is_internal_and_rejected_is_external},
            {"the_raiser_facing_entries_are_the_external_ones", t_the_raiser_facing_entries_are_the_external_ones},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_eight_hashes", t_lock_ends_with_the_head_of_eight_hashes})
