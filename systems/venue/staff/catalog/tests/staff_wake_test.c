#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/venue/staff/catalog/staff_before_wake.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {staff_before_wake, staff_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&staff_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {staff_lock, staff_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&staff_catalog, lock, STAFF_CLOCK_WAKE), "");
}

CTEST_SUITE("staff_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
