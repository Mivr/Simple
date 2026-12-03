#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/foreign/front_foreign.h"
#include "systems/front/foreign/front_foreign_lock.h"
#include "systems/venue/people/catalog/people_catalog.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= front_foreign_lock_len; position++) {
        bool starts_line = position == 0 || front_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(front_foreign_lock + position, line, length) == 0) found++;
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

static void t_catalog_is_front_foreign_in_scope_fifteen_with_four_entries(ctest_t *test) {
    CHECK_EQ_STR(test, front_foreign.name, "front.foreign");
    CHECK_EQ_U64(test, front_foreign.scope, 15);
    CHECK_EQ_U64(test, front_foreign.entry_count, 4);
    CHECK_EQ_U64(test, front_foreign.library_count, 0);
}

static void t_lists_the_people_facts_by_pointer(ctest_t *test) {
    CHECK(test, front_foreign.entries[0] == &people_added_entry);
    CHECK(test, front_foreign.entries[1] == &people_named_entry);
    CHECK(test, front_foreign.entries[2] == &people_email_set_entry);
    CHECK(test, front_foreign.entries[3] == &people_removed_entry);
}

static void t_kinds_are_numbered_from_the_foreign_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, FRONT_FOREIGN_PEOPLE_ADDED, 15 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, FRONT_FOREIGN_PEOPLE_NAMED, 15 * EV_SCOPE_KINDS + 1);
    CHECK_EQ_U64(test, FRONT_FOREIGN_PEOPLE_EMAIL_SET, 15 * EV_SCOPE_KINDS + 2);
    CHECK_EQ_U64(test, FRONT_FOREIGN_PEOPLE_REMOVED, 15 * EV_SCOPE_KINDS + 3);
}

static void t_each_kind_resolves_to_the_owner_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&front_foreign, FRONT_FOREIGN_PEOPLE_ADDED) == &people_added_entry);
    CHECK(test, evcat_entry(&front_foreign, FRONT_FOREIGN_PEOPLE_NAMED) == &people_named_entry);
    CHECK(test, evcat_entry(&front_foreign, FRONT_FOREIGN_PEOPLE_EMAIL_SET) == &people_email_set_entry);
    CHECK(test, evcat_entry(&front_foreign, FRONT_FOREIGN_PEOPLE_REMOVED) == &people_removed_entry);
    CHECK(test, evcat_entry(&front_foreign, FRONT_FOREIGN_PEOPLE_REMOVED + 1) == NULL);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 front.foreign 15\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 people.added "), 1);
    CHECK_EQ_U64(test, count_lines("1 people.named "), 1);
    CHECK_EQ_U64(test, count_lines("2 people.email_set "), 1);
    CHECK_EQ_U64(test, count_lines("3 people.removed "), 1);
    CHECK_EQ_U64(test, count_lines("head 4 "), 1);
}

static void t_lock_hash_lines_equal_the_owner_entry_hashes(ctest_t *test) {
    CHECK(test, hash_line_holds(0, &people_added_entry));
    CHECK(test, hash_line_holds(1, &people_named_entry));
    CHECK(test, hash_line_holds(2, &people_email_set_entry));
    CHECK(test, hash_line_holds(3, &people_removed_entry));
}

static void t_lock_hash_lines_equal_the_owner_lock_lines(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("0 people.added d119a25ebf43b8808f530a129f56062546463bb910800a65577a1a85aeb49d8d\n"), 1);
    CHECK_EQ_U64(test, count_lines("1 people.named 15b3fe506ca3d7927e45bd54efe94444deda75bfa7c5f8dd7e00d7b43f275be0\n"), 1);
    CHECK_EQ_U64(test, count_lines("2 people.email_set 7848a653a38d998781af3d1d916baa55951d239a7391360c629b04448578e445\n"), 1);
    CHECK_EQ_U64(test, count_lines("3 people.removed cd8d947372c5cbd301ddc0aa270bed815e6ef27d67108f75911766ddb875c7de\n"), 1);
}

static void t_lock_carries_the_owner_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range field person 1 4294967295\n"), 4);
    CHECK_EQ_U64(test, count_lines("range field name_bytes 0 64\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field name_bytes 1 64\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field email_bytes 0 64\n"), 2);
}

CTEST_SUITE("front_foreign_entries",
            {"catalog_is_front_foreign_in_scope_fifteen_with_four_entries",
             t_catalog_is_front_foreign_in_scope_fifteen_with_four_entries},
            {"lists_the_people_facts_by_pointer", t_lists_the_people_facts_by_pointer},
            {"kinds_are_numbered_from_the_foreign_scope_base", t_kinds_are_numbered_from_the_foreign_scope_base},
            {"each_kind_resolves_to_the_owner_entry", t_each_kind_resolves_to_the_owner_entry},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_hash_lines_equal_the_owner_entry_hashes", t_lock_hash_lines_equal_the_owner_entry_hashes},
            {"lock_hash_lines_equal_the_owner_lock_lines", t_lock_hash_lines_equal_the_owner_lock_lines},
            {"lock_carries_the_owner_ranges", t_lock_carries_the_owner_ranges})
