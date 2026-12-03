#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/catalog/reservations_lock.h"

static void t_reservations_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&reservations_catalog, &report), EVCAT_OK);
}

static void t_reservations_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&reservations_catalog, reservations_lock, reservations_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_a_lock_with_one_byte_changed_is_refused(ctest_t *test) {
    static uint8_t copy[65536];
    evcat_lock_report report;
    CHECK(test, reservations_lock_len < sizeof copy);
    for (size_t byte = 0; byte < reservations_lock_len; byte++) copy[byte] = reservations_lock[byte];
    copy[reservations_lock_len - 3] = (uint8_t)(copy[reservations_lock_len - 3] ^ 1);
    CHECK(test, evcat_lock_check(&reservations_catalog, copy, reservations_lock_len, &report) != EVCAT_LOCK_OK);
}

CTEST_SUITE("reservations_lock",
            {"reservations_catalog_layout_holds", t_reservations_catalog_layout_holds},
            {"reservations_lock_matches", t_reservations_lock_matches},
            {"a_lock_with_one_byte_changed_is_refused", t_a_lock_with_one_byte_changed_is_refused})
