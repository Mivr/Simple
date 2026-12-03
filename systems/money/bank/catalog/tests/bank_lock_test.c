#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/catalog/bank_lock.h"

static void t_bank_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&bank_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_bank_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&bank_catalog, bank_lock, bank_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_is_stale_when_an_entry_is_cut_off(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = bank_catalog;
    shorter.entry_count = BANK_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, bank_lock, bank_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

static void t_a_moved_range_line_is_found(ctest_t *test) {
    evcat_lock_report report;
    static ev_entry changed;
    static ev_field rows[3];
    static const ev_entry *entries[BANK_ENTRIES];
    static ev_catalog altered;
    changed = bank_raise_refused_entry;
    altered = bank_catalog;
    for (uint16_t index = 0; index < 3; index++) rows[index] = bank_raise_refused_entry.fields[index];
    rows[1].high = BANK_NOTIFY_CARD_GAP + 1;
    changed.fields = rows;
    for (uint16_t index = 0; index < BANK_ENTRIES; index++) entries[index] = bank_catalog.entries[index];
    entries[BANK_OWN_ENTRIES - 1] = &changed;
    altered.entries = entries;
    CHECK_EQ_I64(test, evcat_lock_check(&altered, bank_lock, bank_lock_len, &report), EVCAT_LOCK_RANGE_CHANGED);
}

CTEST_SUITE("bank_lock",
            {"bank_layout_holds", t_bank_layout_holds},
            {"bank_lock_matches", t_bank_lock_matches},
            {"the_lock_is_stale_when_an_entry_is_cut_off", t_the_lock_is_stale_when_an_entry_is_cut_off},
            {"a_moved_range_line_is_found", t_a_moved_range_line_is_found})
