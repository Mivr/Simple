#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/tests/listing_kit.h"
#include "systems/outside/icash/catalog/icash_before_wake.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/catalog/icash_lock.h"

static void t_no_listed_kind_moves(ctest_t *test) {
    listing_text before = {icash_before_wake, icash_before_wake_len};
    CHECK_EQ_STR(test, listing_kinds_moved(&icash_catalog, before), "");
}

static void t_every_listing_lock_is_produced_again(ctest_t *test) {
    listing_text lock = {icash_lock, icash_lock_len};
    CHECK_EQ_STR(test, listing_lock_stale(&icash_catalog, lock, ICASH_CLOCK_WAKE), "");
}

CTEST_SUITE("icash_wake",
            {"no_listed_kind_moves", t_no_listed_kind_moves},
            {"every_listing_lock_is_produced_again", t_every_listing_lock_is_produced_again})
