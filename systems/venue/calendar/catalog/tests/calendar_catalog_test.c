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
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/calendar/catalog/calendar_lock.h"

static const char *const entry_names[CALENDAR_ENTRIES] = {
    "calendar.put_event", "calendar.put_name", "calendar.put_slug", "calendar.put_brand", "calendar.drop_event",
    "calendar.put_event_series", "calendar.put_series", "calendar.drop_series", "calendar.drop_event_gap",
    "calendar.drop_series_gap", "calendar.event_set", "calendar.event_named", "calendar.event_slugged",
    "calendar.brand_set", "calendar.event_removed", "calendar.rejected", "calendar.event_series_set",
    "calendar.series_set", "calendar.series_removed", "calendar.answered", "clock.tick", "call.asked", "call.reply",
    "declare.row", "clock.wake"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= calendar_lock_len; position++) {
        bool starts_line = position == 0 || calendar_lock[position - 1] == '\n';
        if (starts_line && memcmp(calendar_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_venue_calendar_in_scope_one_with_25_entries(ctest_t *test) {
    CHECK_EQ_STR(test, calendar_catalog.name, "venue.calendar");
    CHECK_EQ_U64(test, calendar_catalog.scope, 1);
    CHECK_EQ_U64(test, calendar_catalog.entry_count, CALENDAR_ENTRIES);
    CHECK_EQ_U64(test, calendar_catalog.library_count, CALENDAR_LIBRARIES);
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, calendar_catalog.libraries[0] == &clock_library);
    CHECK(test, calendar_catalog.libraries[1] == &call_library);
    CHECK(test, calendar_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_lists_no_caller_and_no_request_or_verdict_entry(ctest_t *test) {
    for (uint16_t index = 0; index < calendar_catalog.entry_count; index++) {
        const char *name = calendar_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "caller.", 7) != 0);
        CHECK(test, strncmp(name, "call.request", 12) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_kinds_are_numbered_from_the_scope_base_in_entry_order(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_PUT_EVENT, 4096);
    CHECK_EQ_U64(test, CALENDAR_DROP_SERIES_GAP, 4105);
    CHECK_EQ_U64(test, CALENDAR_EVENT_SET, 4106);
    CHECK_EQ_U64(test, CALENDAR_SERIES_REMOVED, 4114);
    CHECK_EQ_U64(test, CALENDAR_ANSWERED, 4115);
    CHECK_EQ_U64(test, CALENDAR_DECLARE_ROW, 4119);
    CHECK_EQ_U64(test, CALENDAR_CLOCK_WAKE, 4120);
    for (uint16_t index = 0; index < CALENDAR_ENTRIES; index++)
        CHECK_EQ_STR(test, evcat_entry(&calendar_catalog, CALENDAR_PUT_EVENT + index)->name, entry_names[index]);
}

static void t_each_own_kind_resolves_to_its_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_PUT_EVENT) == &calendar_put_event_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_DROP_EVENT) == &calendar_drop_event_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_DROP_SERIES_GAP) == &calendar_drop_series_gap_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_EVENT_SET) == &calendar_event_set_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_BRAND_SET) == &calendar_brand_set_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_REJECTED) == &calendar_rejected_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_SERIES_SET) == &calendar_series_set_entry);
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_ANSWERED) == &calendar_answered_entry);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&calendar_catalog, CALENDAR_CLOCK_WAKE + 1) == NULL);
    CHECK(test, evcat_entry(&calendar_catalog, 0) == NULL);
    CHECK(test, evcat_entry(&calendar_catalog, 2 * EV_SCOPE_KINDS) == NULL);
}

static void t_mirror_inputs_and_facts_are_external_and_answered_is_internal(ctest_t *test) {
    for (uint16_t index = 0; index < CALENDAR_ENTRIES; index++) {
        const ev_entry *entry = calendar_catalog.entries[index];
        CHECK_EQ_I64(test, entry->border, index == 19 ? EV_INTERNAL : EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    }
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[64];
    CHECK_EQ_U64(test, count_lines("lock 1 venue.calendar 1\n"), 1);
    for (unsigned index = 0; index < CALENDAR_ENTRIES; index++) {
        snprintf(line, sizeof line, "%u %s ", index, entry_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
    CHECK_EQ_U64(test, count_lines("head 25 52af3a2f8946ffe91316499b46555c9e2ad634d20796996f4b6f1f4e446345e3\n"), 1);
}

static void t_lock_holds_the_ranges_of_the_facts_and_none_for_mirror_inputs(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range "), 42);
    CHECK_EQ_U64(test, count_lines("range field brand 1 8\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field text_bytes 0 56\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field name_bytes 0 56\n"), 2);
    CHECK_EQ_U64(test, count_lines("range field reason 1 5\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field outcome 1 6\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field offset 0 9223372036854775807\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field first_night 0 84005\n"), 1);
}

static void t_lock_head_is_the_chain_of_its_25_hashes(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    CHECK(test, evcat_head(&calendar_catalog, CALENDAR_ENTRIES, head));
    CHECK(test, evcat_head(&calendar_catalog, 1, head));
    CHECK(test, !evcat_head(&calendar_catalog, CALENDAR_ENTRIES + 1, head));
}

CTEST_SUITE("calendar_catalog",
            {"catalog_is_venue_calendar_in_scope_one_with_25_entries",
             t_catalog_is_venue_calendar_in_scope_one_with_25_entries},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"lists_no_caller_and_no_request_or_verdict_entry", t_lists_no_caller_and_no_request_or_verdict_entry},
            {"kinds_are_numbered_from_the_scope_base_in_entry_order",
             t_kinds_are_numbered_from_the_scope_base_in_entry_order},
            {"each_own_kind_resolves_to_its_entry", t_each_own_kind_resolves_to_its_entry},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_no_entry",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_no_entry},
            {"mirror_inputs_and_facts_are_external_and_answered_is_internal",
             t_mirror_inputs_and_facts_are_external_and_answered_is_internal},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_holds_the_ranges_of_the_facts_and_none_for_mirror_inputs",
             t_lock_holds_the_ranges_of_the_facts_and_none_for_mirror_inputs},
            {"lock_head_is_the_chain_of_its_25_hashes", t_lock_head_is_the_chain_of_its_25_hashes})
