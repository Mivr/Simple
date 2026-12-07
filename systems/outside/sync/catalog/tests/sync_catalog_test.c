#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/outside/sync/catalog/sync_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {SYNC_RUN_WANTED, 16384, &sync_run_wanted_entry}, {SYNC_ANSWERED, 16385, &sync_answered_entry},
    {SYNC_CLOCK_TICK, 16386, &clock_tick_entry}, {SYNC_CALL_ASKED, 16387, &call_asked_entry},
    {SYNC_CALL_REPLY, 16388, &call_reply_entry}, {SYNC_DECLARE_ROW, 16389, &declare_row_entry},
    {SYNC_SIGNIN_FETCH_NOW, 16390, &signin_fetch_now_entry},
    {SYNC_SIGNIN_FETCH_STATUS, 16391, &signin_fetch_status_entry},
    {SYNC_CLOCK_WAKE, 16392, &clock_wake_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= sync_lock_len; position++) {
        bool starts_line = position == 0 || sync_lock[position - 1] == '\n';
        if (starts_line && memcmp(sync_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_outside_sync_in_scope_four(ctest_t *test) {
    CHECK_EQ_STR(test, sync_catalog.name, "outside.sync");
    CHECK_EQ_U64(test, sync_catalog.scope, 4);
    CHECK_EQ_U64(test, sync_catalog.entry_count, SYNC_ENTRY_COUNT);
    CHECK_EQ_U64(test, sync_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, sync_catalog.library_count, SYNC_LIBRARY_COUNT);
    CHECK_EQ_U64(test, SYNC_ENTRY_COUNT, SYNC_OWN_COUNT + 7);
}

static void t_lists_clock_call_declare_and_signin(ctest_t *test) {
    const ev_catalog *const order[] = {&clock_library, &call_library, &declare_library, &signin_library};
    for (size_t index = 0; index < 4; index++) CHECK(test, sync_catalog.libraries[index] == order[index]);
    CHECK(test, evcat_entry(&sync_catalog, SYNC_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&sync_catalog, SYNC_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&sync_catalog, SYNC_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&sync_catalog, SYNC_DECLARE_ROW) == &declare_row_entry);
}

static void t_only_the_two_fetch_entries_of_signin_are_listed(ctest_t *test) {
    CHECK(test, evcat_entry(&sync_catalog, SYNC_SIGNIN_FETCH_NOW) == &signin_fetch_now_entry);
    CHECK(test, evcat_entry(&sync_catalog, SYNC_SIGNIN_FETCH_STATUS) == &signin_fetch_status_entry);
    for (size_t index = 0; index < sync_catalog.entry_count; index++) {
        CHECK(test, sync_catalog.entries[index] != &signin_issuer_entry);
        CHECK(test, sync_catalog.entries[index] != &signin_keys_wanted_entry);
        CHECK(test, sync_catalog.entries[index] != &signin_keys_fetched_entry);
    }
}

static void t_the_foreign_call_kinds_are_not_listed(ctest_t *test) {
    for (size_t index = 0; index < sync_catalog.entry_count; index++) {
        CHECK(test, sync_catalog.entries[index] != &call_request_3_entry);
        CHECK(test, strcmp(sync_catalog.entries[index]->name, "endpoints.verdict") != 0);
    }
}

static void t_the_connectors_own_records_are_not_listed(ctest_t *test) {
    for (size_t index = 0; index < sync_catalog.entry_count; index++) {
        const char *name = sync_catalog.entries[index]->name;
        CHECK(test, strstr(name, "started") == NULL);
        CHECK(test, strstr(name, "ended") == NULL);
        CHECK(test, strstr(name, "unsure") == NULL);
        CHECK(test, strstr(name, "imported_call") == NULL);
    }
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 4 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&sync_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, sync_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&sync_catalog, SYNC_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&sync_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&sync_catalog, 5 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 outside.sync 4\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_nine_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 9 067acdb82455b6a276423fc2979f8eb1ade1ebe1387fa2dad392df8db1c031aa\n"), 1);
    CHECK(test, evcat_head(&sync_catalog, 9, head));
    CHECK(test, !evcat_head(&sync_catalog, 10, head));
}

CTEST_SUITE("sync_catalog",
            {"catalog_is_outside_sync_in_scope_four", t_catalog_is_outside_sync_in_scope_four},
            {"lists_clock_call_declare_and_signin", t_lists_clock_call_declare_and_signin},
            {"only_the_two_fetch_entries_of_signin_are_listed", t_only_the_two_fetch_entries_of_signin_are_listed},
            {"the_foreign_call_kinds_are_not_listed", t_the_foreign_call_kinds_are_not_listed},
            {"the_connectors_own_records_are_not_listed", t_the_connectors_own_records_are_not_listed},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_nine_hashes", t_lock_ends_with_the_head_of_nine_hashes})
