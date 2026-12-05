#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/outside/d1/catalog/d1_before_wake.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/catalog/d1_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {d1_before_wake, d1_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&d1_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {d1_lock, d1_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&d1_catalog, lock, D1_CLOCK_WAKE), "");
}

CTEST_SUITE("d1_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
