#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/foreign/money_foreign_lock.h"

enum { EXPECTED_ENTRIES = 19 };

static const ev_entry *const expected_entries[EXPECTED_ENTRIES] = {
    &call_request_2_entry,
    &endpoints_verdict_entry,
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_event_series_set_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &staff_shifts_position_set_entry,
    &staff_shifts_defaults_set_entry,
    &staff_shifts_row_set_entry,
    &staff_shifts_row_dropped_entry,
    &staff_shifts_event_frozen_entry,
    &notify_raise_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
};

static const char *const expected_names[EXPECTED_ENTRIES] = {
    "call.request_2",
    "endpoints.verdict",
    "calendar.event_set",
    "calendar.event_named",
    "calendar.event_slugged",
    "calendar.event_removed",
    "calendar.event_series_set",
    "people.added",
    "people.named",
    "people.email_set",
    "people.removed",
    "staff.shifts_position_set",
    "staff.shifts_defaults_set",
    "staff.shifts_row_set",
    "staff.shifts_row_dropped",
    "staff.shifts_event_frozen",
    "notify.raise",
    "notify.opened",
    "notify.rejected",
};

static const char *const expected_hashes[EXPECTED_ENTRIES] = {
    "66d987e8e8793c1b91211c7bc7e17bc88f3ca54cd3563f2dd6ecd96bcafae998",
    "cb64345ca050d8da554b08391e4116d6eaa652935427cbac8556fbdf88a85483",
    "9b70ac725488073223529c8ac797e8cbb400150335619c2b10edb62f55f6672d",
    "7eac8abae45d7e961965ad328345ab9d00f1e86c9df382f0a79490535cdbe4e1",
    "e9d6bc964b3533cdc4393db04832a43c31e7e688d6cc4c1342e69cd70f5858bc",
    "c8b7bd90c9ce375d2950a41bb437feeaa3872c9f1e8fa0e9535a466252c97140",
    "231083d8bad6aa0cd0ac911501fa9402cb8457bf8ca29a0fff52281b5c5c0153",
    "d119a25ebf43b8808f530a129f56062546463bb910800a65577a1a85aeb49d8d",
    "15b3fe506ca3d7927e45bd54efe94444deda75bfa7c5f8dd7e00d7b43f275be0",
    "7848a653a38d998781af3d1d916baa55951d239a7391360c629b04448578e445",
    "cd8d947372c5cbd301ddc0aa270bed815e6ef27d67108f75911766ddb875c7de",
    "5a6b1459186d632a480eee2962207d89cd68dce0fa78b5a8b7140af507532214",
    "b50d1b9abe48d5185eeecaf0d84d0e1f11b06e9ade4cb69f4e0c76e5def0348f",
    "7902d10ef941e3273c11b9b4db336af4a9f941f6c31f326826d89f17b85ffe53",
    "4b33727923ae2dffde65070368bd04670dccfdd20ad1ca10325965364ed69718",
    "787e1a0d092c7d09b7b14d1dbfe188f3fef4b218cf941aaee9eb6a518fdb506d",
    "9d45380a9051b7869f950d7071da261de74b271a58cf1d47c3594e29979c635b",
    "3ce54c0669c28e628dd17d288cc89130ca098e2f9bd50bf54df76c6d3359a3f6",
    "dce6002b17a354d26acb9715e91bd5d92ed666a384c9750d8aceb6dbf95c173b",
};

static const uint16_t expected_kinds[EXPECTED_ENTRIES] = {
    MONEY_FOREIGN_CALL_REQUEST_2,
    MONEY_FOREIGN_ENDPOINTS_VERDICT,
    MONEY_FOREIGN_CALENDAR_EVENT_SET,
    MONEY_FOREIGN_CALENDAR_EVENT_NAMED,
    MONEY_FOREIGN_CALENDAR_EVENT_SLUGGED,
    MONEY_FOREIGN_CALENDAR_EVENT_REMOVED,
    MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET,
    MONEY_FOREIGN_PEOPLE_ADDED,
    MONEY_FOREIGN_PEOPLE_NAMED,
    MONEY_FOREIGN_PEOPLE_EMAIL_SET,
    MONEY_FOREIGN_PEOPLE_REMOVED,
    MONEY_FOREIGN_STAFF_SHIFTS_POSITION_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET,
    MONEY_FOREIGN_STAFF_SHIFTS_ROW_DROPPED,
    MONEY_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN,
    MONEY_FOREIGN_NOTIFY_RAISE,
    MONEY_FOREIGN_NOTIFY_OPENED,
    MONEY_FOREIGN_NOTIFY_REJECTED,
};

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= money_foreign_lock_len; position++) {
        bool starts_line = position == 0 || money_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(money_foreign_lock + position, line, length) == 0) found++;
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

static bool owner_line_holds(size_t index) {
    char line[EVCAT_LOCK_LINE_BYTES];
    snprintf(line, sizeof line, "%zu %s %s\n", index, expected_names[index], expected_hashes[index]);
    return count_lines(line) == 1;
}

static void t_catalog_is_money_foreign_in_scope_fifteen_with_nineteen_entries(ctest_t *test) {
    CHECK_EQ_STR(test, money_foreign.name, "money.foreign");
    CHECK_EQ_U64(test, money_foreign.scope, 15);
    CHECK_EQ_U64(test, money_foreign.entry_count, EXPECTED_ENTRIES);
    CHECK_EQ_U64(test, money_foreign.library_count, 0);
}

static void t_lists_call_request_2_and_endpoints_verdict(ctest_t *test) {
    CHECK(test, money_foreign.entries[0] == &call_request_2_entry);
    CHECK(test, money_foreign.entries[1] == &endpoints_verdict_entry);
    CHECK_EQ_U64(test, MONEY_FOREIGN_CALL_REQUEST_2, 15 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, MONEY_FOREIGN_ENDPOINTS_VERDICT, 15 * EV_SCOPE_KINDS + 1);
}

static void t_lists_every_entry_by_pointer_in_order(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        CHECK(test, money_foreign.entries[index] == expected_entries[index]);
        CHECK_EQ_STR(test, money_foreign.entries[index]->name, expected_names[index]);
    }
}

static void t_kinds_are_numbered_from_the_foreign_scope_base(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        CHECK_EQ_U64(test, expected_kinds[index], 15 * EV_SCOPE_KINDS + index);
    }
}

static void t_each_kind_resolves_to_its_entry(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        CHECK(test, evcat_entry(&money_foreign, expected_kinds[index]) == expected_entries[index]);
    }
    CHECK(test, evcat_entry(&money_foreign, MONEY_FOREIGN_NOTIFY_REJECTED + 1) == NULL);
}

static void t_lists_venue_facts_and_notify_kinds(ctest_t *test) {
    CHECK_EQ_U64(test, MONEY_FOREIGN_PEOPLE_ADDED, 15 * EV_SCOPE_KINDS + 7);
    CHECK_EQ_U64(test, MONEY_FOREIGN_STAFF_SHIFTS_ROW_SET, 15 * EV_SCOPE_KINDS + 13);
    CHECK_EQ_U64(test, MONEY_FOREIGN_NOTIFY_RAISE, 15 * EV_SCOPE_KINDS + 16);
    CHECK_EQ_U64(test, MONEY_FOREIGN_NOTIFY_OPENED, 15 * EV_SCOPE_KINDS + 17);
    CHECK_EQ_U64(test, MONEY_FOREIGN_NOTIFY_REJECTED, 15 * EV_SCOPE_KINDS + 18);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    char line[EVCAT_LOCK_LINE_BYTES];
    CHECK_EQ_U64(test, count_lines("lock 1 money.foreign 15\n"), 1);
    CHECK_EQ_U64(test, count_lines("head 19 "), 1);
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        snprintf(line, sizeof line, "%zu %s ", index, expected_names[index]);
        CHECK_EQ_U64(test, count_lines(line), 1);
    }
}

static void t_lock_hash_lines_equal_the_owner_entry_hashes(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        CHECK(test, hash_line_holds(index, expected_entries[index]));
    }
}

static void t_lock_hash_lines_equal_the_owner_lock_lines(ctest_t *test) {
    for (size_t index = 0; index < EXPECTED_ENTRIES; index++) {
        CHECK(test, owner_line_holds(index));
    }
}

static void t_lock_carries_the_owner_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range field ticket.tool 0 159\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field args_bytes 0 65472\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field verdict 1 6\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field person 1 4294967295\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field name_bytes 1 64\n"), 1);
}

CTEST_SUITE("money_foreign_entries",
            {"catalog_is_money_foreign_in_scope_fifteen_with_nineteen_entries",
             t_catalog_is_money_foreign_in_scope_fifteen_with_nineteen_entries},
            {"lists_call_request_2_and_endpoints_verdict", t_lists_call_request_2_and_endpoints_verdict},
            {"lists_every_entry_by_pointer_in_order", t_lists_every_entry_by_pointer_in_order},
            {"kinds_are_numbered_from_the_foreign_scope_base", t_kinds_are_numbered_from_the_foreign_scope_base},
            {"each_kind_resolves_to_its_entry", t_each_kind_resolves_to_its_entry},
            {"lists_venue_facts_and_notify_kinds", t_lists_venue_facts_and_notify_kinds},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_hash_lines_equal_the_owner_entry_hashes", t_lock_hash_lines_equal_the_owner_entry_hashes},
            {"lock_hash_lines_equal_the_owner_lock_lines", t_lock_hash_lines_equal_the_owner_lock_lines},
            {"lock_carries_the_owner_ranges", t_lock_carries_the_owner_ranges})
