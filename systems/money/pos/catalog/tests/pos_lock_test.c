#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/catalog/pos_lock.h"

enum { REJECTED_INDEX = POS_REJECTED - POS_PUT_ITEM, REASON_FIELD = 1 };

static void t_pos_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&pos_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_pos_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&pos_catalog, pos_lock, pos_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_is_stale_when_an_entry_is_cut_off(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = pos_catalog;
    shorter.entry_count = POS_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, pos_lock, pos_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

static void t_a_moved_range_line_is_found(ctest_t *test) {
    evcat_lock_report report;
    static ev_entry changed;
    static ev_field rows[EV_MAX_FIELDS];
    static const ev_entry *entries[POS_ENTRIES];
    static ev_catalog altered;
    changed = pos_rejected_entry;
    altered = pos_catalog;
    for (uint16_t index = 0; index < pos_rejected_entry.field_count; index++) rows[index] = pos_rejected_entry.fields[index];
    rows[REASON_FIELD].high = POS_REJECT_NOT_DISCARDABLE + 1;
    changed.fields = rows;
    for (uint16_t index = 0; index < POS_ENTRIES; index++) entries[index] = pos_catalog.entries[index];
    entries[REJECTED_INDEX] = &changed;
    altered.entries = entries;
    CHECK_EQ_I64(test, evcat_lock_check(&altered, pos_lock, pos_lock_len, &report), EVCAT_LOCK_RANGE_CHANGED);
}

static void t_a_changed_field_type_is_found(ctest_t *test) {
    evcat_lock_report report;
    static ev_entry changed;
    static ev_field rows[EV_MAX_FIELDS];
    static const ev_entry *entries[POS_ENTRIES];
    static ev_catalog altered;
    changed = pos_put_item_entry;
    altered = pos_catalog;
    for (uint16_t index = 0; index < pos_put_item_entry.field_count; index++) rows[index] = pos_put_item_entry.fields[index];
    rows[0].scalar = EV_I32;
    changed.fields = rows;
    for (uint16_t index = 0; index < POS_ENTRIES; index++) entries[index] = pos_catalog.entries[index];
    entries[0] = &changed;
    altered.entries = entries;
    CHECK_EQ_I64(test, evcat_lock_check(&altered, pos_lock, pos_lock_len, &report), EVCAT_LOCK_ENTRY_CHANGED);
}

CTEST_SUITE("pos_lock",
            {"pos_layout_holds", t_pos_layout_holds},
            {"pos_lock_matches", t_pos_lock_matches},
            {"the_lock_is_stale_when_an_entry_is_cut_off", t_the_lock_is_stale_when_an_entry_is_cut_off},
            {"a_moved_range_line_is_found", t_a_moved_range_line_is_found},
            {"a_changed_field_type_is_found", t_a_changed_field_type_is_found})
