#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/people/catalog/people_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {PEOPLE_ADD, 8192, &people_add_entry}, {PEOPLE_UPDATE, 8193, &people_update_entry},
    {PEOPLE_REMOVE, 8194, &people_remove_entry}, {PEOPLE_ADDED, 8195, &people_added_entry},
    {PEOPLE_NAMED, 8196, &people_named_entry}, {PEOPLE_EMAIL_SET, 8197, &people_email_set_entry},
    {PEOPLE_REMOVED, 8198, &people_removed_entry}, {PEOPLE_REJECTED, 8199, &people_rejected_entry},
    {PEOPLE_ANSWERED, 8200, &people_answered_entry}, {PEOPLE_SEED_NEXT, 8201, &people_seed_next_entry},
    {PEOPLE_IMPORTED_CALL, 8202, &people_imported_call_entry}, {PEOPLE_CLOCK_TICK, 8203, &clock_tick_entry},
    {PEOPLE_CALL_ASKED, 8204, &call_asked_entry}, {PEOPLE_CALL_REPLY, 8205, &call_reply_entry},
    {PEOPLE_DECLARE_ROW, 8206, &declare_row_entry}, {PEOPLE_CALLER_ASK, 8207, &caller_ask_entry},
    {PEOPLE_CALLER_KNOWN, 8208, &caller_known_entry}, {PEOPLE_CALLER_GONE, 8209, &caller_gone_entry},
    {PEOPLE_CALLER_REFUSED, 8210, &caller_refused_entry},
    {PEOPLE_CLOCK_WAKE, 8211, &clock_wake_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= people_lock_len; position++) {
        bool starts_line = position == 0 || people_lock[position - 1] == '\n';
        if (starts_line && memcmp(people_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_venue_people_in_scope_two(ctest_t *test) {
    CHECK_EQ_STR(test, people_catalog.name, "venue.people");
    CHECK_EQ_U64(test, people_catalog.scope, 2);
    CHECK_EQ_U64(test, people_catalog.entry_count, PEOPLE_ENTRY_COUNT);
    CHECK_EQ_U64(test, people_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, people_catalog.library_count, PEOPLE_LIBRARY_COUNT);
}

static void t_call_and_caller_libraries_listed(ctest_t *test) {
    CHECK(test, people_catalog.libraries[1] == &call_library);
    CHECK(test, people_catalog.libraries[3] == &caller_library);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALLER_ASK) == &caller_ask_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALLER_KNOWN) == &caller_known_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALLER_GONE) == &caller_gone_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CALLER_REFUSED) == &caller_refused_entry);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    const ev_catalog *const order[] = {&clock_library, &call_library, &declare_library, &caller_library};
    for (size_t index = 0; index < 4; index++) CHECK(test, people_catalog.libraries[index] == order[index]);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_DECLARE_ROW) == &declare_row_entry);
}

static void t_the_foreign_call_kinds_are_not_listed(ctest_t *test) {
    for (size_t index = 0; index < people_catalog.entry_count; index++) {
        CHECK(test, people_catalog.entries[index] != &call_request_1_entry);
        CHECK(test, strcmp(people_catalog.entries[index]->name, "endpoints.verdict") != 0);
    }
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 2 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&people_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, people_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&people_catalog, PEOPLE_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&people_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&people_catalog, 3 * EV_SCOPE_KINDS) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 venue.people 2\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_twenty_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 20 665db71c063a87df831cc625171431919f3923dc602776336c31b399c90d1368\n"), 1);
    CHECK(test, evcat_head(&people_catalog, 20, head));
    CHECK(test, !evcat_head(&people_catalog, 21, head));
}

CTEST_SUITE("people_catalog",
            {"catalog_is_venue_people_in_scope_two", t_catalog_is_venue_people_in_scope_two},
            {"call_and_caller_libraries_listed", t_call_and_caller_libraries_listed},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"the_foreign_call_kinds_are_not_listed", t_the_foreign_call_kinds_are_not_listed},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_twenty_hashes", t_lock_ends_with_the_head_of_twenty_hashes})
