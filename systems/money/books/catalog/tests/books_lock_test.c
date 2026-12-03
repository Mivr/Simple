#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/catalog/books_lock.h"

static void t_books_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&books_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_books_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&books_catalog, books_lock, books_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_is_stale_when_an_entry_is_cut_off(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = books_catalog;
    shorter.entry_count = BOOKS_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, books_lock, books_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

static void t_a_moved_range_line_is_found(ctest_t *test) {
    evcat_lock_report report;
    static ev_entry changed;
    static ev_field rows[3];
    static const ev_entry *entries[BOOKS_ENTRIES];
    static ev_catalog altered;
    changed = books_raise_refused_entry;
    altered = books_catalog;
    for (uint16_t index = 0; index < 3; index++) rows[index] = books_raise_refused_entry.fields[index];
    rows[1].high = BOOKS_NOTIFY_CLOSED_CHANGED + 1;
    changed.fields = rows;
    for (uint16_t index = 0; index < BOOKS_ENTRIES; index++) entries[index] = books_catalog.entries[index];
    entries[BOOKS_OWN_ENTRIES - 1] = &changed;
    altered.entries = entries;
    CHECK_EQ_I64(test, evcat_lock_check(&altered, books_lock, books_lock_len, &report), EVCAT_LOCK_RANGE_CHANGED);
}

CTEST_SUITE("books_lock",
            {"books_layout_holds", t_books_layout_holds},
            {"books_lock_matches", t_books_lock_matches},
            {"the_lock_is_stale_when_an_entry_is_cut_off", t_the_lock_is_stale_when_an_entry_is_cut_off},
            {"a_moved_range_line_is_found", t_a_moved_range_line_is_found})
