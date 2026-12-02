#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign_lock.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= kiosk_foreign_lock_len; position++) {
        bool starts_line = position == 0 || kiosk_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(kiosk_foreign_lock + position, line, length) == 0) found++;
    }
    return found;
}

static void t_catalog_is_kiosk_foreign_in_scope_fifteen_with_three_entries(ctest_t *test) {
    CHECK_EQ_STR(test, kiosk_foreign.name, "kiosk.foreign");
    CHECK_EQ_U64(test, kiosk_foreign.scope, 15);
    CHECK_EQ_U64(test, kiosk_foreign.entry_count, 3);
    CHECK_EQ_U64(test, kiosk_foreign.library_count, 0);
}

static void t_each_entry_is_the_tally_entry_by_pointer_in_order(ctest_t *test) {
    CHECK(test, kiosk_foreign.entries[0] == &counts_add_entry);
    CHECK(test, kiosk_foreign.entries[1] == &counts_added_entry);
    CHECK(test, kiosk_foreign.entries[2] == &counts_refused_entry);
}

static void t_kinds_are_numbered_from_the_foreign_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, KIOSK_FOREIGN_COUNTS_ADD, 15 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, KIOSK_FOREIGN_COUNTS_ADDED, 15 * EV_SCOPE_KINDS + 1);
    CHECK_EQ_U64(test, KIOSK_FOREIGN_COUNTS_REFUSED, 15 * EV_SCOPE_KINDS + 2);
}

static void t_each_foreign_kind_resolves_to_the_tally_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&kiosk_foreign, KIOSK_FOREIGN_COUNTS_ADD) == &counts_add_entry);
    CHECK(test, evcat_entry(&kiosk_foreign, KIOSK_FOREIGN_COUNTS_ADDED) == &counts_added_entry);
    CHECK(test, evcat_entry(&kiosk_foreign, KIOSK_FOREIGN_COUNTS_REFUSED) == &counts_refused_entry);
    CHECK(test, evcat_entry(&kiosk_foreign, KIOSK_FOREIGN_COUNTS_REFUSED + 1) == NULL);
}

static void t_foreign_kinds_are_not_the_tally_own_kinds(ctest_t *test) {
    CHECK(test, KIOSK_FOREIGN_COUNTS_ADD != COUNTS_ADD);
    CHECK(test, KIOSK_FOREIGN_COUNTS_ADDED != COUNTS_ADDED);
    CHECK(test, KIOSK_FOREIGN_COUNTS_REFUSED != COUNTS_REFUSED);
}

static void t_desk_slots_are_the_foreign_entries_in_the_same_order(ctest_t *test) {
    CHECK_EQ_U64(test, desk_module.slot_count, kiosk_foreign.entry_count);
    CHECK(test, desk_module.slots[0] == kiosk_foreign.entries[0]);
    CHECK(test, desk_module.slots[1] == kiosk_foreign.entries[1]);
    CHECK(test, desk_module.slots[2] == kiosk_foreign.entries[2]);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 kiosk.foreign 15\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 counts.add "), 1);
    CHECK_EQ_U64(test, count_lines("1 counts.added "), 1);
    CHECK_EQ_U64(test, count_lines("2 counts.refused "), 1);
    CHECK_EQ_U64(test, count_lines("head 3 "), 1);
}

static void t_lock_carries_the_owner_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range field counter 1 1000\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field amount -1000 1000\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field label_bytes 0 32\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field total -5000 5000\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field counter 1 64\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field reason 1 2\n"), 1);
}

CTEST_SUITE("kiosk_foreign_entries",
            {"catalog_is_kiosk_foreign_in_scope_fifteen_with_three_entries",
             t_catalog_is_kiosk_foreign_in_scope_fifteen_with_three_entries},
            {"each_entry_is_the_tally_entry_by_pointer_in_order", t_each_entry_is_the_tally_entry_by_pointer_in_order},
            {"kinds_are_numbered_from_the_foreign_scope_base", t_kinds_are_numbered_from_the_foreign_scope_base},
            {"each_foreign_kind_resolves_to_the_tally_entry", t_each_foreign_kind_resolves_to_the_tally_entry},
            {"foreign_kinds_are_not_the_tally_own_kinds", t_foreign_kinds_are_not_the_tally_own_kinds},
            {"desk_slots_are_the_foreign_entries_in_the_same_order",
             t_desk_slots_are_the_foreign_entries_in_the_same_order},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_carries_the_owner_ranges", t_lock_carries_the_owner_ranges})
