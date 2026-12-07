#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"
#include "systems/venue/feedback/catalog/feedback_lock.h"

typedef struct expected_kind {
    uint16_t kind;
    uint16_t number;
    const ev_entry *entry;
} expected_kind;

static const expected_kind expected[] = {
    {FEEDBACK_OPEN, 20480, &feedback_open_entry}, {FEEDBACK_EDIT, 20481, &feedback_edit_entry},
    {FEEDBACK_SET_STATUS, 20482, &feedback_set_status_entry}, {FEEDBACK_COMMENT, 20483, &feedback_comment_entry},
    {FEEDBACK_OPENED, 20484, &feedback_opened_entry}, {FEEDBACK_EDITED, 20485, &feedback_edited_entry},
    {FEEDBACK_STATUS_SET, 20486, &feedback_status_set_entry}, {FEEDBACK_COMMENTED, 20487, &feedback_commented_entry},
    {FEEDBACK_REJECTED, 20488, &feedback_rejected_entry}, {FEEDBACK_ANSWERED, 20489, &feedback_answered_entry},
    {FEEDBACK_CLOCK_TICK, 20490, &clock_tick_entry}, {FEEDBACK_CALL_ASKED, 20491, &call_asked_entry},
    {FEEDBACK_CALL_REPLY, 20492, &call_reply_entry}, {FEEDBACK_DECLARE_ROW, 20493, &declare_row_entry},
    {FEEDBACK_CLOCK_WAKE, 20494, &clock_wake_entry}};

enum { EXPECTED_COUNT = sizeof expected / sizeof expected[0] };

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= feedback_lock_len; position++) {
        bool starts_line = position == 0 || feedback_lock[position - 1] == '\n';
        if (starts_line && memcmp(feedback_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_venue_feedback_in_scope_five(ctest_t *test) {
    CHECK_EQ_STR(test, feedback_catalog.name, "venue.feedback");
    CHECK_EQ_U64(test, feedback_catalog.scope, 5);
    CHECK_EQ_U64(test, feedback_catalog.entry_count, FEEDBACK_ENTRY_COUNT);
    CHECK_EQ_U64(test, feedback_catalog.entry_count, EXPECTED_COUNT);
    CHECK_EQ_U64(test, feedback_catalog.library_count, FEEDBACK_LIBRARY_COUNT);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    const ev_catalog *const order[] = {&clock_library, &call_library, &declare_library};
    for (size_t index = 0; index < 3; index++) CHECK(test, feedback_catalog.libraries[index] == order[index]);
    CHECK(test, evcat_entry(&feedback_catalog, FEEDBACK_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&feedback_catalog, FEEDBACK_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&feedback_catalog, FEEDBACK_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&feedback_catalog, FEEDBACK_DECLARE_ROW) == &declare_row_entry);
}

static void t_the_foreign_call_kinds_are_not_listed(ctest_t *test) {
    for (size_t index = 0; index < feedback_catalog.entry_count; index++) {
        CHECK(test, feedback_catalog.entries[index] != &call_request_1_entry);
        CHECK(test, strcmp(feedback_catalog.entries[index]->name, "endpoints.verdict") != 0);
        CHECK(test, strstr(feedback_catalog.entries[index]->name, "caller.") == NULL);
        CHECK(test, strstr(feedback_catalog.entries[index]->name, "imported_call") == NULL);
    }
}

static void t_every_kind_has_the_number_the_design_gives(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        CHECK_EQ_U64(test, expected[index].kind, expected[index].number);
        CHECK_EQ_U64(test, expected[index].kind, 5 * EV_SCOPE_KINDS + index);
        CHECK(test, evcat_entry(&feedback_catalog, expected[index].kind) == expected[index].entry);
        CHECK(test, feedback_catalog.entries[index] == expected[index].entry);
    }
}

static void t_no_two_kinds_collide_and_none_lies_past_the_last(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_COUNT; index++)
        for (size_t other = index + 1; other < EXPECTED_COUNT; other++) {
            CHECK(test, expected[index].kind != expected[other].kind);
            CHECK(test, expected[index].entry != expected[other].entry);
        }
    CHECK(test, evcat_entry(&feedback_catalog, FEEDBACK_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&feedback_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&feedback_catalog, 4 * EV_SCOPE_KINDS) == NULL);
}

static void t_the_entries_are_internal_and_follow_the_old_kinds(ctest_t *test) {
    CHECK_EQ_STR(test, feedback_opened_entry.name, "feedback.opened");
    CHECK_EQ_STR(test, feedback_edited_entry.name, "feedback.edited");
    CHECK_EQ_STR(test, feedback_status_set_entry.name, "feedback.status_set");
    CHECK_EQ_STR(test, feedback_commented_entry.name, "feedback.commented");
    CHECK_EQ_STR(test, feedback_rejected_entry.name, "feedback.rejected");
    for (size_t index = 0; index < FEEDBACK_ANSWERED - FEEDBACK_OPEN + 1; index++) {
        CHECK_EQ_I64(test, expected[index].entry->border, EV_INTERNAL);
        CHECK_EQ_I64(test, expected[index].entry->use, EV_CONSUMED);
    }
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 venue.feedback 5\n"), 1);
    for (size_t index = 0; index < EXPECTED_COUNT; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected[index].entry->name);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_ends_with_the_head_of_fifteen_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK_EQ_U64(test, count_lines("head "), 1);
    CHECK_EQ_U64(test, count_lines("head 15 2d7e162171e6e21a5deb8555fa1e6b43664c8fb8f0d74c10be29d65186db2e3d\n"), 1);
    CHECK(test, evcat_head(&feedback_catalog, 15, head));
    CHECK(test, !evcat_head(&feedback_catalog, 16, head));
}

CTEST_SUITE("feedback_catalog",
            {"catalog_is_venue_feedback_in_scope_five", t_catalog_is_venue_feedback_in_scope_five},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"the_foreign_call_kinds_are_not_listed", t_the_foreign_call_kinds_are_not_listed},
            {"every_kind_has_the_number_the_design_gives", t_every_kind_has_the_number_the_design_gives},
            {"no_two_kinds_collide_and_none_lies_past_the_last", t_no_two_kinds_collide_and_none_lies_past_the_last},
            {"the_entries_are_internal_and_follow_the_old_kinds", t_the_entries_are_internal_and_follow_the_old_kinds},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_ends_with_the_head_of_fifteen_hashes", t_lock_ends_with_the_head_of_fifteen_hashes})
