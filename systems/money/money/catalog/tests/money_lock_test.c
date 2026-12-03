#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/money/catalog/money_lock.h"

static void t_money_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&money_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_money_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&money_catalog, money_lock, money_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_lock_is_stale_when_an_entry_is_cut_off(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = money_catalog;
    shorter.entry_count = MONEY_ENTRIES - 1;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, money_lock, money_lock_len, &report), EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("money_lock",
            {"money_layout_holds", t_money_layout_holds},
            {"money_lock_matches", t_money_lock_matches},
            {"the_lock_is_stale_when_an_entry_is_cut_off", t_the_lock_is_stale_when_an_entry_is_cut_off})
