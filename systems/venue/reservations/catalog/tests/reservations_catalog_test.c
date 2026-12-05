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
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/reservations_lock.h"

enum { INPUT_FIRST = 0, INPUT_LAST = 4, FACT_FIRST = 5, FACT_LAST = 14, ASK_FIRST = 15, ASK_LAST = 19 };

static const ev_entry *const own_entries[RESERVATIONS_OWN_ENTRY_COUNT] = {
    &reservations_put_entry, &reservations_put_cancelled_entry, &reservations_drop_entry,
    &reservations_apply_entry, &reservations_fail_entry, &reservations_set_entry,
    &reservations_cancelled_at_entry, &reservations_text_set_entry, &reservations_removed_entry,
    &reservations_changed_outside_entry, &reservations_requested_entry, &reservations_applied_entry,
    &reservations_failed_entry, &reservations_change_forgotten_entry, &reservations_rejected_entry,
    &reservations_book_entry, &reservations_update_entry, &reservations_cancel_entry,
    &reservations_reinstate_entry, &reservations_answered_entry};

static const char *const own_names[RESERVATIONS_OWN_ENTRY_COUNT] = {
    "reservations.put", "reservations.put_cancelled", "reservations.drop", "reservations.apply",
    "reservations.fail", "reservations.set", "reservations.cancelled_at", "reservations.text_set",
    "reservations.removed", "reservations.changed_outside", "reservations.requested", "reservations.applied",
    "reservations.failed", "reservations.change_forgotten", "reservations.rejected", "reservations.book",
    "reservations.update", "reservations.cancel", "reservations.reinstate", "reservations.answered"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= reservations_lock_len; position++) {
        bool starts_line = position == 0 || reservations_lock[position - 1] == '\n';
        if (starts_line && memcmp(reservations_lock + position, line, length) == 0) found++;
    }
    return found;
}

static bool hash_line_holds(size_t index, const ev_entry *entry) {
    uint8_t hash[EVCAT_HASH_BYTES];
    char line[EVCAT_LOCK_LINE_BYTES];
    int used = snprintf(line, sizeof line, "%zu %s ", index, entry->name);
    if (!evcat_entry_hash(entry, hash)) return false;
    for (size_t byte = 0; byte < EVCAT_HASH_BYTES; byte++) {
        used += snprintf(line + used, sizeof line - (size_t)used, "%02x", hash[byte]);
    }
    snprintf(line + used, sizeof line - (size_t)used, "\n");
    return count_lines(line) == 1;
}

static void t_catalog_is_venue_reservations_in_scope_three(ctest_t *test) {
    CHECK_EQ_STR(test, reservations_catalog.name, "venue.reservations");
    CHECK_EQ_U64(test, reservations_catalog.scope, 3);
    CHECK_EQ_U64(test, reservations_catalog.entry_count, RESERVATIONS_ENTRY_COUNT);
    CHECK_EQ_U64(test, reservations_catalog.entry_count, 25);
    CHECK_EQ_U64(test, reservations_catalog.library_count, RESERVATIONS_LIBRARY_COUNT);
}

static void t_kinds_are_numbered_from_the_scope_base(ctest_t *test) {
    for (uint16_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        CHECK(test, evcat_entry(&reservations_catalog, (uint16_t)(3 * EV_SCOPE_KINDS + index)) == own_entries[index]);
    }
    CHECK_EQ_U64(test, RESERVATIONS_PUT, 3 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, RESERVATIONS_SET, 3 * EV_SCOPE_KINDS + 5);
    CHECK_EQ_U64(test, RESERVATIONS_REQUESTED, 3 * EV_SCOPE_KINDS + 10);
    CHECK_EQ_U64(test, RESERVATIONS_BOOK, 3 * EV_SCOPE_KINDS + 15);
    CHECK_EQ_U64(test, RESERVATIONS_ANSWERED, 3 * EV_SCOPE_KINDS + 19);
}

static void t_the_own_entries_have_their_names_in_order(ctest_t *test) {
    for (size_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        CHECK_EQ_STR(test, reservations_catalog.entries[index]->name, own_names[index]);
        CHECK(test, reservations_catalog.entries[index] == own_entries[index]);
    }
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, reservations_catalog.libraries[0] == &clock_library);
    CHECK(test, reservations_catalog.libraries[1] == &call_library);
    CHECK(test, reservations_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&reservations_catalog, RESERVATIONS_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&reservations_catalog, RESERVATIONS_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&reservations_catalog, RESERVATIONS_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&reservations_catalog, RESERVATIONS_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&reservations_catalog, RESERVATIONS_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_the_foreign_kinds_are_not_listed_here(ctest_t *test) {
    for (uint16_t index = 0; index < reservations_catalog.entry_count; index++) {
        const char *name = reservations_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "call.request_", 13) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
    }
}

static void t_outbound_facts_are_external(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_set_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, reservations_removed_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, reservations_requested_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, reservations_applied_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, reservations_failed_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, reservations_change_forgotten_entry.border, EV_EXTERNAL);
}

static void t_the_other_facts_stay_inside(ctest_t *test) {
    CHECK_EQ_I64(test, reservations_cancelled_at_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, reservations_text_set_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, reservations_changed_outside_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, reservations_rejected_entry.border, EV_INTERNAL);
}

static void t_mirror_inputs_are_external_and_owned_here(ctest_t *test) {
    for (size_t index = INPUT_FIRST; index <= INPUT_LAST; index++) {
        CHECK_EQ_I64(test, own_entries[index]->border, EV_EXTERNAL);
    }
}

static void t_asks_and_answers_stay_inside(ctest_t *test) {
    for (size_t index = ASK_FIRST; index <= ASK_LAST; index++) {
        CHECK_EQ_I64(test, own_entries[index]->border, EV_INTERNAL);
    }
    CHECK_EQ_U64(test, FACT_FIRST, INPUT_LAST + 1);
    CHECK_EQ_U64(test, ASK_FIRST, FACT_LAST + 1);
}

static void t_every_own_entry_is_consumed(ctest_t *test) {
    for (size_t index = 0; index < RESERVATIONS_OWN_ENTRY_COUNT; index++) {
        CHECK_EQ_I64(test, own_entries[index]->use, EV_CONSUMED);
    }
}

static void t_the_lock_holds_one_hash_line_per_entry(ctest_t *test) {
    for (size_t index = 0; index < reservations_catalog.entry_count; index++) {
        CHECK(test, hash_line_holds(index, reservations_catalog.entries[index]));
    }
}

static void t_the_lock_head_counts_the_entries(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    char line[EVCAT_LOCK_LINE_BYTES];
    int used = snprintf(line, sizeof line, "head %u ", (unsigned)reservations_catalog.entry_count);
    CHECK(test, evcat_head(&reservations_catalog, reservations_catalog.entry_count, head));
    for (size_t byte = 0; byte < EVCAT_HASH_BYTES; byte++) {
        used += snprintf(line + used, sizeof line - (size_t)used, "%02x", head[byte]);
    }
    snprintf(line + used, sizeof line - (size_t)used, "\n");
    CHECK_EQ_U64(test, count_lines(line), 1);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_none(ctest_t *test) {
    CHECK(test, evcat_entry(&reservations_catalog, (uint16_t)(3 * EV_SCOPE_KINDS + RESERVATIONS_ENTRY_COUNT)) == NULL);
    CHECK(test, evcat_entry(&reservations_catalog, (uint16_t)(2 * EV_SCOPE_KINDS)) == NULL);
    CHECK(test, evcat_entry(&reservations_catalog, (uint16_t)(4 * EV_SCOPE_KINDS)) == NULL);
}

CTEST_SUITE("reservations_catalog",
            {"catalog_is_venue_reservations_in_scope_three", t_catalog_is_venue_reservations_in_scope_three},
            {"kinds_are_numbered_from_the_scope_base", t_kinds_are_numbered_from_the_scope_base},
            {"the_own_entries_have_their_names_in_order", t_the_own_entries_have_their_names_in_order},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"the_foreign_kinds_are_not_listed_here", t_the_foreign_kinds_are_not_listed_here},
            {"outbound_facts_are_external", t_outbound_facts_are_external},
            {"the_other_facts_stay_inside", t_the_other_facts_stay_inside},
            {"mirror_inputs_are_external_and_owned_here", t_mirror_inputs_are_external_and_owned_here},
            {"asks_and_answers_stay_inside", t_asks_and_answers_stay_inside},
            {"every_own_entry_is_consumed", t_every_own_entry_is_consumed},
            {"the_lock_holds_one_hash_line_per_entry", t_the_lock_holds_one_hash_line_per_entry},
            {"the_lock_head_counts_the_entries", t_the_lock_head_counts_the_entries},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_none",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_none})
