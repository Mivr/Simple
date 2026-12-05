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
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_lock.h"

enum { REQUEST_FIRST = 0, REQUEST_LAST = 8, FACT_FIRST = 9, FACT_LAST = 21, ANSWER_FIRST = 22, ANSWER_LAST = 24 };

static const ev_entry *const own_entries[STAFF_OWN_ENTRY_COUNT] = {
    &staff_shifts_put_position_entry, &staff_shifts_put_defaults_entry, &staff_shifts_assign_entry,
    &staff_shifts_unassign_entry, &staff_shifts_add_entry, &staff_shifts_remove_entry,
    &staff_contracts_put_entry, &staff_contracts_put_role_entry, &staff_contracts_approve_entry,
    &staff_shifts_position_set_entry, &staff_shifts_defaults_set_entry, &staff_shifts_row_set_entry,
    &staff_shifts_row_dropped_entry, &staff_shifts_note_set_entry, &staff_shifts_event_frozen_entry,
    &staff_shifts_rejected_entry, &staff_contracts_contract_set_entry, &staff_contracts_role_set_entry,
    &staff_contracts_approved_entry, &staff_contracts_planned_set_entry, &staff_contracts_rejected_entry,
    &staff_raise_refused_entry, &staff_answered_shifts_entry, &staff_answered_report_entry,
    &staff_answered_records_entry};

static const char *const own_names[STAFF_OWN_ENTRY_COUNT] = {
    "staff.shifts_put_position", "staff.shifts_put_defaults", "staff.shifts_assign", "staff.shifts_unassign",
    "staff.shifts_add", "staff.shifts_remove", "staff.contracts_put", "staff.contracts_put_role",
    "staff.contracts_approve", "staff.shifts_position_set", "staff.shifts_defaults_set", "staff.shifts_row_set",
    "staff.shifts_row_dropped", "staff.shifts_note_set", "staff.shifts_event_frozen", "staff.shifts_rejected",
    "staff.contracts_contract_set", "staff.contracts_role_set", "staff.contracts_approved",
    "staff.contracts_planned_set", "staff.contracts_rejected", "staff.raise_refused", "staff.answered_shifts",
    "staff.answered_report", "staff.answered_records"};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= staff_lock_len; position++) {
        bool starts_line = position == 0 || staff_lock[position - 1] == '\n';
        if (starts_line && memcmp(staff_lock + position, line, length) == 0) found++;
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

static void t_catalog_is_venue_staff_in_scope_four(ctest_t *test) {
    CHECK_EQ_STR(test, staff_catalog.name, "venue.staff");
    CHECK_EQ_U64(test, staff_catalog.scope, 4);
    CHECK_EQ_U64(test, staff_catalog.entry_count, STAFF_ENTRY_COUNT);
    CHECK_EQ_U64(test, staff_catalog.entry_count, 30);
    CHECK_EQ_U64(test, staff_catalog.library_count, STAFF_LIBRARY_COUNT);
}

static void t_kinds_are_numbered_from_the_scope_base(ctest_t *test) {
    for (uint16_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        CHECK(test, evcat_entry(&staff_catalog, (uint16_t)(4 * EV_SCOPE_KINDS + index)) == own_entries[index]);
    }
    CHECK_EQ_U64(test, STAFF_SHIFTS_PUT_POSITION, 4 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, STAFF_CONTRACTS_PUT, 4 * EV_SCOPE_KINDS + 6);
    CHECK_EQ_U64(test, STAFF_SHIFTS_POSITION_SET, 4 * EV_SCOPE_KINDS + 9);
    CHECK_EQ_U64(test, STAFF_RAISE_REFUSED, 4 * EV_SCOPE_KINDS + 21);
    CHECK_EQ_U64(test, STAFF_ANSWERED_RECORDS, 4 * EV_SCOPE_KINDS + 24);
}

static void t_the_own_entries_have_their_names_in_order(ctest_t *test) {
    for (size_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        CHECK_EQ_STR(test, staff_catalog.entries[index]->name, own_names[index]);
        CHECK(test, staff_catalog.entries[index] == own_entries[index]);
    }
}

static void t_lists_clock_call_and_declare(ctest_t *test) {
    CHECK(test, staff_catalog.libraries[0] == &clock_library);
    CHECK(test, staff_catalog.libraries[1] == &call_library);
    CHECK(test, staff_catalog.libraries[2] == &declare_library);
    CHECK(test, evcat_entry(&staff_catalog, STAFF_CLOCK_TICK) == &clock_tick_entry);
    CHECK(test, evcat_entry(&staff_catalog, STAFF_CALL_ASKED) == &call_asked_entry);
    CHECK(test, evcat_entry(&staff_catalog, STAFF_CALL_REPLY) == &call_reply_entry);
    CHECK(test, evcat_entry(&staff_catalog, STAFF_DECLARE_ROW) == &declare_row_entry);
    CHECK(test, evcat_entry(&staff_catalog, STAFF_CLOCK_WAKE) == &clock_wake_entry);
}

static void t_the_foreign_kinds_are_not_listed_here(ctest_t *test) {
    for (uint16_t index = 0; index < staff_catalog.entry_count; index++) {
        const char *name = staff_catalog.entries[index]->name;
        CHECK(test, strncmp(name, "call.request_", 13) != 0);
        CHECK(test, strcmp(name, "endpoints.verdict") != 0);
        CHECK(test, strncmp(name, "notify.", 7) != 0);
    }
}

static void t_the_facts_money_copies_are_external(ctest_t *test) {
    CHECK_EQ_I64(test, staff_shifts_position_set_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, staff_shifts_defaults_set_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, staff_shifts_row_set_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, staff_shifts_row_dropped_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, staff_shifts_event_frozen_entry.border, EV_EXTERNAL);
}

static void t_every_other_entry_stays_inside(ctest_t *test) {
    size_t external = 0;
    for (size_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        if (own_entries[index]->border == EV_EXTERNAL) external++;
    }
    CHECK_EQ_U64(test, external, 5);
    CHECK_EQ_I64(test, staff_shifts_note_set_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, staff_shifts_rejected_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, staff_contracts_planned_set_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, staff_contracts_rejected_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, staff_raise_refused_entry.border, EV_INTERNAL);
}

static void t_requests_and_answers_stay_inside(ctest_t *test) {
    for (size_t index = REQUEST_FIRST; index <= REQUEST_LAST; index++) {
        CHECK_EQ_I64(test, own_entries[index]->border, EV_INTERNAL);
    }
    for (size_t index = ANSWER_FIRST; index <= ANSWER_LAST; index++) {
        CHECK_EQ_I64(test, own_entries[index]->border, EV_INTERNAL);
    }
    CHECK_EQ_U64(test, FACT_FIRST, REQUEST_LAST + 1);
    CHECK_EQ_U64(test, ANSWER_FIRST, FACT_LAST + 1);
}

static void t_every_own_entry_is_consumed(ctest_t *test) {
    for (size_t index = 0; index < STAFF_OWN_ENTRY_COUNT; index++) {
        CHECK_EQ_I64(test, own_entries[index]->use, EV_CONSUMED);
    }
}

static void t_the_lock_holds_one_hash_line_per_entry(ctest_t *test) {
    for (size_t index = 0; index < staff_catalog.entry_count; index++) {
        CHECK(test, hash_line_holds(index, staff_catalog.entries[index]));
    }
}

static void t_the_lock_head_counts_the_entries(ctest_t *test) {
    uint8_t head[EVCAT_HASH_BYTES];
    char line[EVCAT_LOCK_LINE_BYTES];
    int used = snprintf(line, sizeof line, "head %u ", (unsigned)staff_catalog.entry_count);
    CHECK(test, evcat_head(&staff_catalog, staff_catalog.entry_count, head));
    for (size_t byte = 0; byte < EVCAT_HASH_BYTES; byte++) {
        used += snprintf(line + used, sizeof line - (size_t)used, "%02x", head[byte]);
    }
    snprintf(line + used, sizeof line - (size_t)used, "\n");
    CHECK_EQ_U64(test, count_lines(line), 1);
}

static void t_kinds_past_the_last_entry_and_of_other_scopes_have_none(ctest_t *test) {
    CHECK(test, evcat_entry(&staff_catalog, (uint16_t)(4 * EV_SCOPE_KINDS + STAFF_ENTRY_COUNT)) == NULL);
    CHECK(test, evcat_entry(&staff_catalog, (uint16_t)(3 * EV_SCOPE_KINDS)) == NULL);
    CHECK(test, evcat_entry(&staff_catalog, (uint16_t)(5 * EV_SCOPE_KINDS)) == NULL);
}

CTEST_SUITE("staff_catalog",
            {"catalog_is_venue_staff_in_scope_four", t_catalog_is_venue_staff_in_scope_four},
            {"kinds_are_numbered_from_the_scope_base", t_kinds_are_numbered_from_the_scope_base},
            {"the_own_entries_have_their_names_in_order", t_the_own_entries_have_their_names_in_order},
            {"lists_clock_call_and_declare", t_lists_clock_call_and_declare},
            {"the_foreign_kinds_are_not_listed_here", t_the_foreign_kinds_are_not_listed_here},
            {"the_facts_money_copies_are_external", t_the_facts_money_copies_are_external},
            {"every_other_entry_stays_inside", t_every_other_entry_stays_inside},
            {"requests_and_answers_stay_inside", t_requests_and_answers_stay_inside},
            {"every_own_entry_is_consumed", t_every_own_entry_is_consumed},
            {"the_lock_holds_one_hash_line_per_entry", t_the_lock_holds_one_hash_line_per_entry},
            {"the_lock_head_counts_the_entries", t_the_lock_head_counts_the_entries},
            {"kinds_past_the_last_entry_and_of_other_scopes_have_none",
             t_kinds_past_the_last_entry_and_of_other_scopes_have_none})
