#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/demo_tally/counts/catalog/counts_before_wake.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {counts_before_wake, counts_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&counts_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {counts_lock, counts_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&counts_catalog, lock, COUNTS_CLOCK_WAKE), "");
}

CTEST_SUITE("counts_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
