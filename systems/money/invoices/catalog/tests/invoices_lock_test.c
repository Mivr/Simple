#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/catalog/invoices_lock.h"

static void t_invoices_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&invoices_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_invoices_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&invoices_catalog, invoices_lock, invoices_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_is_stale_when_an_entry_is_cut_off(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = invoices_catalog;
    shorter.entry_count = INVOICES_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, invoices_lock, invoices_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

static void t_a_moved_range_line_is_found(ctest_t *test) {
    evcat_lock_report report;
    static ev_entry changed;
    static ev_field rows[3];
    static const ev_entry *entries[INVOICES_ENTRIES];
    static ev_catalog altered;
    changed = invoices_raise_refused_entry;
    altered = invoices_catalog;
    for (uint16_t index = 0; index < 3; index++) rows[index] = invoices_raise_refused_entry.fields[index];
    rows[1].high = INVOICES_NOTIFY_UNPAID + 1;
    changed.fields = rows;
    for (uint16_t index = 0; index < INVOICES_ENTRIES; index++) entries[index] = invoices_catalog.entries[index];
    entries[INVOICES_OWN_ENTRIES - 1] = &changed;
    altered.entries = entries;
    CHECK_EQ_I64(test, evcat_lock_check(&altered, invoices_lock, invoices_lock_len, &report), EVCAT_LOCK_RANGE_CHANGED);
}

CTEST_SUITE("invoices_lock",
            {"invoices_layout_holds", t_invoices_layout_holds},
            {"invoices_lock_matches", t_invoices_lock_matches},
            {"the_lock_is_stale_when_an_entry_is_cut_off", t_the_lock_is_stale_when_an_entry_is_cut_off},
            {"a_moved_range_line_is_found", t_a_moved_range_line_is_found})
