#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/foreign/venue_foreign_lock.h"

static size_t count_lines(const char *line) {
    size_t found = 0;
    size_t length = strlen(line);
    for (size_t position = 0; position + length <= venue_foreign_lock_len; position++) {
        bool starts_line = position == 0 || venue_foreign_lock[position - 1] == '\n';
        if (starts_line && memcmp(venue_foreign_lock + position, line, length) == 0) found++;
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

static void t_catalog_is_venue_foreign_in_scope_fifteen_with_seven_entries(ctest_t *test) {
    CHECK_EQ_STR(test, venue_foreign.name, "venue.foreign");
    CHECK_EQ_U64(test, venue_foreign.scope, 15);
    CHECK_EQ_U64(test, venue_foreign.entry_count, 7);
    CHECK_EQ_U64(test, venue_foreign.library_count, 0);
}

static void t_lists_call_request_1_and_endpoints_verdict(ctest_t *test) {
    CHECK(test, venue_foreign.entries[0] == &call_request_1_entry);
    CHECK(test, venue_foreign.entries[1] == &endpoints_verdict_entry);
}

static void t_kinds_are_numbered_from_the_foreign_scope_base(ctest_t *test) {
    CHECK_EQ_U64(test, VENUE_FOREIGN_CALL_REQUEST_1, 15 * EV_SCOPE_KINDS + 0);
    CHECK_EQ_U64(test, VENUE_FOREIGN_ENDPOINTS_VERDICT, 15 * EV_SCOPE_KINDS + 1);
}

static void t_each_foreign_kind_resolves_to_the_library_entry(ctest_t *test) {
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_CALL_REQUEST_1) == &call_request_1_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_ENDPOINTS_VERDICT) == &endpoints_verdict_entry);
}

static void t_lock_names_the_catalog_and_every_entry_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("lock 1 venue.foreign 15\n"), 1);
    CHECK_EQ_U64(test, count_lines("0 call.request_1 "), 1);
    CHECK_EQ_U64(test, count_lines("1 endpoints.verdict "), 1);
    CHECK_EQ_U64(test, count_lines("head 7 "), 1);
}

static void t_lock_hash_lines_equal_the_library_entry_hashes(ctest_t *test) {
    CHECK(test, hash_line_holds(0, &call_request_1_entry));
    CHECK(test, hash_line_holds(1, &endpoints_verdict_entry));
}

static void t_lock_hash_lines_equal_the_library_lock_lines(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("0 call.request_1 25fd9a1b373a01d79f6b385c6f466f3d8e636491c744dbc24d58455d6d4d1b08\n"), 1);
    CHECK_EQ_U64(test, count_lines("1 endpoints.verdict cb64345ca050d8da554b08391e4116d6eaa652935427cbac8556fbdf88a85483\n"), 1);
}

static void t_lock_carries_the_owner_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("range field ticket.tool 0 159\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field args_bytes 0 65472\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field verdict 1 6\n"), 1);
    CHECK_EQ_U64(test, count_lines("range field row 0 191\n"), 1);
}

static void t_lists_the_money_and_front_entries_by_pointer(ctest_t *test) {
    CHECK(test, venue_foreign.entries[2] == &money_sales_night_figures_entry);
    CHECK(test, venue_foreign.entries[3] == &books_fiscal_device_set_entry);
    CHECK(test, venue_foreign.entries[4] == &notify_raise_entry);
    CHECK(test, venue_foreign.entries[5] == &notify_opened_entry);
    CHECK(test, venue_foreign.entries[6] == &notify_rejected_entry);
}

static void t_money_and_front_kinds_follow_the_first_two(ctest_t *test) {
    CHECK_EQ_U64(test, VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES, 15 * EV_SCOPE_KINDS + 2);
    CHECK_EQ_U64(test, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET, 15 * EV_SCOPE_KINDS + 3);
    CHECK_EQ_U64(test, VENUE_FOREIGN_NOTIFY_RAISE, 15 * EV_SCOPE_KINDS + 4);
    CHECK_EQ_U64(test, VENUE_FOREIGN_NOTIFY_OPENED, 15 * EV_SCOPE_KINDS + 5);
    CHECK_EQ_U64(test, VENUE_FOREIGN_NOTIFY_REJECTED, 15 * EV_SCOPE_KINDS + 6);
}

static void t_money_and_front_kinds_resolve_to_the_owner_entries(ctest_t *test) {
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES) == &money_sales_night_figures_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET) == &books_fiscal_device_set_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_NOTIFY_RAISE) == &notify_raise_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_NOTIFY_OPENED) == &notify_opened_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_NOTIFY_REJECTED) == &notify_rejected_entry);
    CHECK(test, evcat_entry(&venue_foreign, VENUE_FOREIGN_NOTIFY_REJECTED + 1) == NULL);
}

static void t_lock_names_the_money_and_front_entries_once(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("2 money.sales_night_figures "), 1);
    CHECK_EQ_U64(test, count_lines("3 books.fiscal_device_set "), 1);
    CHECK_EQ_U64(test, count_lines("4 notify.raise "), 1);
    CHECK_EQ_U64(test, count_lines("5 notify.opened "), 1);
    CHECK_EQ_U64(test, count_lines("6 notify.rejected "), 1);
}

static void t_lock_hash_lines_equal_the_owner_entry_hashes(ctest_t *test) {
    CHECK(test, hash_line_holds(2, &money_sales_night_figures_entry));
    CHECK(test, hash_line_holds(3, &books_fiscal_device_set_entry));
    CHECK(test, hash_line_holds(4, &notify_raise_entry));
    CHECK(test, hash_line_holds(5, &notify_opened_entry));
    CHECK(test, hash_line_holds(6, &notify_rejected_entry));
}

static void t_lock_hash_lines_equal_the_owner_lock_lines(ctest_t *test) {
    CHECK_EQ_U64(test, count_lines("2 money.sales_night_figures 5bcb455f0567b63aa564eac922dd7b06fa6348a6af3a139b6db2b67d32a66c17\n"), 1);
    CHECK_EQ_U64(test, count_lines("3 books.fiscal_device_set 2b110b4a0e8078eacbba26aa78d4d9fbcc03a2dca71209f815f23bfb41aa89b9\n"), 1);
    CHECK_EQ_U64(test, count_lines("4 notify.raise 9d45380a9051b7869f950d7071da261de74b271a58cf1d47c3594e29979c635b\n"), 1);
    CHECK_EQ_U64(test, count_lines("5 notify.opened 3ce54c0669c28e628dd17d288cc89130ca098e2f9bd50bf54df76c6d3359a3f6\n"), 1);
    CHECK_EQ_U64(test, count_lines("6 notify.rejected dce6002b17a354d26acb9715e91bd5d92ed666a384c9750d8aceb6dbf95c173b\n"), 1);
}

CTEST_SUITE("venue_foreign_entries",
            {"catalog_is_venue_foreign_in_scope_fifteen_with_seven_entries",
             t_catalog_is_venue_foreign_in_scope_fifteen_with_seven_entries},
            {"lists_call_request_1_and_endpoints_verdict", t_lists_call_request_1_and_endpoints_verdict},
            {"kinds_are_numbered_from_the_foreign_scope_base", t_kinds_are_numbered_from_the_foreign_scope_base},
            {"each_foreign_kind_resolves_to_the_library_entry", t_each_foreign_kind_resolves_to_the_library_entry},
            {"lock_names_the_catalog_and_every_entry_once", t_lock_names_the_catalog_and_every_entry_once},
            {"lock_hash_lines_equal_the_library_entry_hashes", t_lock_hash_lines_equal_the_library_entry_hashes},
            {"lock_hash_lines_equal_the_library_lock_lines", t_lock_hash_lines_equal_the_library_lock_lines},
            {"lock_carries_the_owner_ranges", t_lock_carries_the_owner_ranges},
            {"lists_the_money_and_front_entries_by_pointer", t_lists_the_money_and_front_entries_by_pointer},
            {"money_and_front_kinds_follow_the_first_two", t_money_and_front_kinds_follow_the_first_two},
            {"money_and_front_kinds_resolve_to_the_owner_entries", t_money_and_front_kinds_resolve_to_the_owner_entries},
            {"lock_names_the_money_and_front_entries_once", t_lock_names_the_money_and_front_entries_once},
            {"lock_hash_lines_equal_the_owner_entry_hashes", t_lock_hash_lines_equal_the_owner_entry_hashes},
            {"lock_hash_lines_equal_the_owner_lock_lines", t_lock_hash_lines_equal_the_owner_lock_lines})
