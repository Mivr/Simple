#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/counts_lock.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/kiosk_desk_lock.h"
#include "lib/rt/evcat/kiosk_foreign_lock.h"
#include "lib/rt/evcat/roll_lock.h"
#include "lib/rt/evcat/runtime_lock.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evdecl/evdecl.h"

static void check_lock(ctest_t *test, const ev_catalog *catalog, const unsigned char *text, size_t len) {
    evcat_lock_report report;
    evcat_report layout;
    CHECK_EQ_I64(test, evcat_check(catalog, &layout), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_lock_check(catalog, text, len, &report), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_U64(test, report.line, 0);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_runtime_lock_holds(ctest_t *test) {
    check_lock(test, &ev_rt_catalog, runtime_lock, runtime_lock_len);
}

static void t_counts_lock_holds(ctest_t *test) {
    check_lock(test, &evcat_counts_catalog, counts_lock, counts_lock_len);
}

static void t_kiosk_desk_lock_holds(ctest_t *test) {
    check_lock(test, &evcat_desk_catalog, kiosk_desk_lock, kiosk_desk_lock_len);
}

static void t_kiosk_foreign_lock_holds(ctest_t *test) {
    check_lock(test, &evcat_kiosk_foreign_catalog, kiosk_foreign_lock, kiosk_foreign_lock_len);
}

static void t_roll_library_lock_holds(ctest_t *test) {
    check_lock(test, &evcat_roll_library, roll_lock, roll_lock_len);
}

static void t_lock_of_one_catalog_fails_another(ctest_t *test) {
    evcat_lock_report report;
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_desk_catalog, counts_lock, counts_lock_len, &report), EVCAT_LOCK_SCOPE);
    CHECK_EQ_STR(test, report.expected, "lock 1 kiosk.desk 1");
    CHECK_EQ_I64(test, evcat_lock_check(&evcat_roll_library, runtime_lock, runtime_lock_len, &report), EVCAT_LOCK_SCOPE);
    CHECK_EQ_STR(test, report.expected, "lock 1 roll library");
}

CTEST_SUITE("evcat_locks",
            {"runtime_lock_holds", t_runtime_lock_holds},
            {"counts_lock_holds", t_counts_lock_holds},
            {"kiosk_desk_lock_holds", t_kiosk_desk_lock_holds},
            {"kiosk_foreign_lock_holds", t_kiosk_foreign_lock_holds},
            {"roll_library_lock_holds", t_roll_library_lock_holds},
            {"lock_of_one_catalog_fails_another", t_lock_of_one_catalog_fails_another})
